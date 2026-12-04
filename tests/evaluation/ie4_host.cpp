// IE4: real certified host/module concurrency and quarantine regression.
#include <chess_lab/chess_core.hpp>
#include <chess_lab/search.hpp>
#include <chess_lab/evaluation.hpp>
#include "ie4_session.hpp"
#include <array>
#include <atomic>
#include <barrier>
#include <chrono>
#include <exception>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif
using namespace chess_lab;
using namespace chess_lab::detail;
void need(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<class F> void rejected(F f){try{f();}catch(const EvaluationError&){return;}throw std::runtime_error("expected quarantine/error");}
struct Fixture {
  std::unique_ptr<ChessCore> core=create_chess_core();
  std::unique_ptr<Position> root=core->initial_position();
  std::array<PieceCode,64> board=repetition_signature(*core,*root).pieces;
  ChessEvalPosition p0=evaluation_snapshot(*core->snapshot(*root));
  ChessEvalPosition p1,p2,ps;
  IE4Dirty first{1,{6},{12},{28}}, second{1,{12},{52},{36}}, sibling{1,{6},{11},{27}};
  Fixture(){
    auto p=core->clone(*root); auto m=core->decode_move(*p,"e2e4");auto u=core->make_move(*p,*m);p1=evaluation_snapshot(*core->snapshot(*p));
    m=core->decode_move(*p,"e7e5");auto v=core->make_move(*p,*m);p2=evaluation_snapshot(*core->snapshot(*p));
    auto s=core->clone(*root);m=core->decode_move(*s,"d2d4");auto w=core->make_move(*s,*m);ps=evaluation_snapshot(*core->snapshot(*s));
  }
};
void session_loop(Evaluator& e,const Fixture& f,int n){
  IE4Session session(e,true,f.board);need(session.active(),"certified session inactive");
  auto a=e.evaluate(f.p1),b=e.evaluate(f.p2),c=e.evaluate(f.ps);
  for(int i=0;i<n;++i){
    session.record(1,f.first,session.needs_snapshot(f.first)?&f.p1:nullptr);
    need(session.evaluate_ready(1,Side::black,nullptr)==a,"first score");
    session.record(2,f.second,nullptr);need(session.evaluate_ready(2,Side::white,nullptr)==b,"second score");
    session.record(1,f.sibling,nullptr);need(session.evaluate_ready(1,Side::black,nullptr)==c,"sibling score");
    need(session.evaluate(1,f.ps)==c,"snapshot score");need(e.usable(),"unexpected quarantine");
  }
}
template<class F> void parallel(int n,F f){
  std::barrier<> start(n);std::vector<std::thread> threads;std::vector<std::exception_ptr> errors(n);
  for(int i=0;i<n;++i)threads.emplace_back([&,i]{start.arrive_and_wait();try{f(i);}catch(...){errors[i]=std::current_exception();}});
  for(auto& t:threads)t.join();for(auto& e:errors)if(e)std::rethrow_exception(e);
}
void search_match(const SearchResult& a,const SearchResult& b){
  need(a.status==SearchStatus::complete&&b.status==a.status&&a.decision==b.decision&&a.score==b.score&&a.principal_variation==b.principal_variation&&a.pv_end==b.pv_end&&a.statistics.visited_nodes==b.statistics.visited_nodes&&a.statistics.evaluator_calls==b.statistics.evaluator_calls,"concurrent search parity");
}
#ifdef CELAB_IE4E1_TEST_HOOK
namespace chess_lab::detail { extern thread_local void (*ie4e1_after_record_hook)(); }
struct RaceGate { std::atomic<bool> reached{false}, release{false}; };
RaceGate *race_gate=nullptr;
void pause_record(){
  race_gate->reached.store(true,std::memory_order_release);
  while(!race_gate->release.load(std::memory_order_acquire))std::this_thread::yield();
}
void inflight_failure(EvaluatorModule& module,const Fixture& f,bool record_failure){
  auto host=module.create("{}");auto& e=*host;
  IE4Session bad(e,true,f.board);bad.record(1,f.first,&f.p1);
  RaceGate gate;race_gate=&gate;std::atomic<bool> entered=false;std::exception_ptr error;
  std::thread worker([&]{try{
    IE4Session s(e,true,f.board);need(s.active(),"race session inactive");
    ie4e1_after_record_hook=+[]{pause_record();};
    entered.store(true,std::memory_order_release);
    rejected([&]{s.record(1,f.first,&f.p1);});
    ie4e1_after_record_hook=nullptr;
    need(!e.usable(),"in-flight record escaped quarantine");
  }catch(...){error=std::current_exception();}});
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
  while(!gate.reached.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
  if(!gate.reached.load(std::memory_order_acquire)){
    gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;
    if(error)std::rethrow_exception(error);throw std::runtime_error("in-flight hook not reached");
  }
  // At this point the other record finished its private arithmetic but has
  // not passed the final atomic usability check. Publish quarantine now.
  bool failed=false;try{
    if(record_failure)bad.record(66,f.first,nullptr);
    else bad.evaluate_ready(1,Side::white,nullptr);
  }catch(const EvaluationError&){failed=true;}catch(...){
    gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;throw;
  }
  bool quarantined=!e.usable();gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;
  if(error)std::rethrow_exception(error);
  need(entered.load()&&failed&&quarantined,"in-flight failure publication failed");
  rejected([&]{bad.record(1,f.first,&f.p1);});
  rejected([&]{e.evaluate(f.p0);});
}
#endif
#ifdef CELAB_IE4E2_TEST_HOOK
namespace chess_lab::detail { extern thread_local void (*ie4e2_after_score_hook)(); }
void inflight_score_failure(EvaluatorModule& module,const Fixture& f,int kind){
  auto host=module.create("{}");auto& e=*host;
  IE4Session bad(e,true,f.board);bad.record(1,f.first,&f.p1);
  RaceGate gate;race_gate=&gate;std::exception_ptr error;
  std::thread worker([&]{try{
    IE4Session s(e,true,f.board);need(s.active(),"score race session inactive");
    s.record(1,f.first,&f.p1);
    ie4e2_after_score_hook=+[]{pause_record();};
    rejected([&]{(void)s.evaluate_ready(1,Side::black,nullptr);});
    ie4e2_after_score_hook=nullptr;
    need(!e.usable(),"in-flight score escaped quarantine");
  }catch(...){error=std::current_exception();}});
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
  while(!gate.reached.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
  if(!gate.reached.load(std::memory_order_acquire)){
    gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;
    if(error)std::rethrow_exception(error);throw std::runtime_error("score hook not reached");
  }
  bool failed=false;try{
    if(kind==0)bad.record(66,f.first,nullptr);
    else if(kind==1)bad.evaluate_ready(1,Side::white,nullptr);
    else {auto broken=f.p0;broken.struct_size=0;e.evaluate(broken);}
  }catch(const EvaluationError&){failed=true;}catch(...){
    gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;throw;
  }
  bool quarantined=!e.usable();gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;
  if(error)std::rethrow_exception(error);
  need(failed&&quarantined,"score failure publication failed");
  rejected([&]{bad.evaluate_ready(1,Side::black,nullptr);});
  rejected([&]{bad.record(1,f.first,&f.p1);});
  rejected([&]{e.evaluate(f.p0);});
}
#endif
#ifdef CELAB_IE4E3_TEST_HOOK
namespace chess_lab::detail { extern thread_local void (*ie4e3_under_generic_lock_hook)(); }
// Keep the actual generic host lock held while a health reader runs. A
// successful query must not wait for evaluation completion. Its true value
// before an in-flight failure is not a promise that the evaluation succeeds.
void usable_during_generic(EvaluatorModule& module,const Fixture& f,bool invalid){
  auto host=module.create("{}");auto& e=*host;
  auto expected=e.evaluate(f.p0);auto p=f.p0;if(invalid)p.struct_size=0;
  RaceGate gate;race_gate=&gate;std::exception_ptr error,reader_error;
  std::atomic<bool> read_done=false;bool observed=false;
  std::thread worker([&]{try{
    ie4e3_under_generic_lock_hook=+[]{pause_record();};
    if(invalid)rejected([&]{(void)e.evaluate(p);});
    else need(e.evaluate(p)==expected,"generic score changed");
    ie4e3_under_generic_lock_hook=nullptr;
  }catch(...){error=std::current_exception();}});
  auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
  while(!gate.reached.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
  if(!gate.reached.load(std::memory_order_acquire)){
    gate.release.store(true,std::memory_order_release);worker.join();race_gate=nullptr;
    if(error)std::rethrow_exception(error);throw std::runtime_error("generic lock hook not reached");
  }
  std::thread reader([&]{try{observed=e.usable();}catch(...){reader_error=std::current_exception();}read_done.store(true,std::memory_order_release);});
  deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
  while(!read_done.load(std::memory_order_acquire)&&std::chrono::steady_clock::now()<deadline)std::this_thread::yield();
  bool independent=read_done.load(std::memory_order_acquire);
  gate.release.store(true,std::memory_order_release);worker.join();reader.join();race_gate=nullptr;
  if(error)std::rethrow_exception(error);if(reader_error)std::rethrow_exception(reader_error);
  need(independent&&observed,"usable blocked on generic evaluator mutex or returned false prematurely");
  parallel(4,[&](int){for(int i=0;i<1000;++i)need(e.usable()!=invalid,"published health state mismatch");});
  if(invalid)rejected([&]{(void)e.evaluate(f.p0);});else need(e.evaluate(f.p0)==expected,"generic evaluation changed");
  auto fresh=module.create("{}");need(fresh->usable()&&fresh->evaluate(f.p0)==expected,"fresh handle recovery failed");
}
#endif
int main(int argc,char** argv){try{
#ifdef CELAB_IE4E3_TEST_HOOK
  need(argc==4,"NNUE, Material and C1 module paths required");
#else
  need(argc==2,"module path required");
#endif
  Fixture f;
  auto module=EvaluatorModule::native(argv[1]);
  // Obtain the private API before any public handle initializes weights.
#ifdef _WIN32
  auto prelib=LoadLibraryA(argv[1]);need(prelib!=nullptr,"preinit load");
  auto get=reinterpret_cast<IE4GetApi>(GetProcAddress(prelib,"celab_ie4_get_api"));
#else
  auto prelib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);need(prelib!=nullptr,"preinit load");
  auto get=reinterpret_cast<IE4GetApi>(dlsym(prelib,"celab_ie4_get_api"));
#endif
  IE4Api pre{};need(get&&get(6,&pre,sizeof pre)==CHESS_EVAL_OK&&pre.create,"preinit private API");
  need(pre.create(0)==nullptr,"private session before network initialization");
#ifdef _WIN32
  FreeLibrary(prelib);
#else
  dlclose(prelib);
#endif
  std::cout<<"E1_PREINIT_PASS\n";
  // Concurrent initialization attempts on one loaded module (including first create).
  std::array<std::unique_ptr<Evaluator>,4> handles;
  parallel(4,[&](int i){handles[i]=module.create("{}");});auto& e=*handles[0];
  // Certification/native/threshold routing regression (no search mutation).
  std::array<PieceCode,64> sparse=empty_piece_squares();
  for(int i=0;i<12;++i)sparse[i]=PieceCode::white_pawn;
  IE4Session low(e,true,sparse);need(!low.active(),"12-piece gate");
  sparse[12]=PieceCode::white_pawn;
  IE4Session high(e,true,sparse);need(high.active(),"13-piece gate");
  IE4Session generic(e,false,f.board);need(!generic.active(),"generic rules gate");
  std::cout<<"IE4_PROD_GATE_PASS 3\n";
  auto ref=e.evaluate(f.p0);for(auto& h:handles)need(h->evaluate(f.p0)==ref,"initialization parity");
  auto history=GameHistory::starting_at(*f.core,*f.root,false);
  auto expected=search(*f.core,*f.root,history,e,{3,true});need(expected.status==SearchStatus::complete,"serial search failed");
  parallel(4,[&](int i){Fixture local;auto h=GameHistory::starting_at(*local.core,*local.root,false);for(int j=0;j<3;++j)search_match(expected,search(*local.core,*local.root,h,*handles[i],{3,true}));});
  std::cout<<"E0_INDEPENDENT_SEARCH_PASS 12\n";
  // Defensive shared-host stress. Not concurrent search on one evaluator.
  parallel(4,[&](int i){if(i==0){for(int j=0;j<4000;++j)need(e.evaluate(f.p0)==ref,"generic concurrent parity");}else session_loop(e,f,1000);});
  std::cout<<"E0_SHARED_HOST_PASS 3000 session iterations 4000 generic calls\n";
  // Confirm an initialized module survives other handle destruction/recreation.
  handles[3].reset();handles[3]=module.create("{}");need(handles[3]->evaluate(f.p0)==ref,"recreated handle");
  // Inject invalid private request, then enforce quarantine for waiting calls.
  IE4Session fail(e,true,f.board);fail.record(1,f.first,&f.p1);
  std::atomic<bool> published=false;std::exception_ptr error;
  std::thread bad([&]{try{rejected([&]{fail.evaluate_ready(1,Side::white,nullptr);});need(!e.usable(),"failure not quarantined");}catch(...){error=std::current_exception();}published.store(true,std::memory_order_release);});
  while(!published.load(std::memory_order_acquire))std::this_thread::yield();bad.join();if(error)std::rethrow_exception(error);
  parallel(4,[&](int){IE4Session s(e,true,f.board);rejected([&]{s.record(1,f.first,&f.p1);});rejected([&]{s.evaluate(0,f.p0);});rejected([&]{s.evaluate_ready(1,Side::black,nullptr);});rejected([&]{e.evaluate(f.p0);});need(!e.usable(),"quarantine lost");});
  need(handles[1]->evaluate(f.p0)==ref,"quarantine leaked across handles");
  EvaluationSelection selected;selected.replace(module,"{}");auto gen=selected.generation();auto broken=f.p0;broken.struct_size=0;rejected([&]{selected.active().evaluate(broken);});need(!selected.active().usable(),"generic quarantine missing");selected.replace(module,"{}");need(selected.generation()==gen+1&&selected.active().evaluate(f.p0)==ref,"replacement failed");
  std::cout<<"E0_QUARANTINE_PASS 16 rejected calls; independent handle and replacement preserved\n";
  // Inspect actual module's symbol visibility without ever invoking initialization.
#ifdef _WIN32
  auto lib=LoadLibraryA(argv[1]);need(lib!=nullptr,"symbol audit load");
  for(auto name:{"nnue_init","celab_load_network","nnue_evaluate_incremental","celab_ie4_get_api","chess_evaluator_get_api"})std::cout<<"E0_EXPORT "<<name<<' '<<(GetProcAddress(lib,name)!=nullptr)<<'\n';FreeLibrary(lib);
#else
  auto lib=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);need(lib!=nullptr,"symbol audit load");
  for(auto name:{"nnue_init","celab_load_network","nnue_evaluate_incremental","celab_ie4_get_api","chess_evaluator_get_api"})std::cout<<"E0_EXPORT "<<name<<' '<<(dlsym(lib,name)!=nullptr)<<'\n';dlclose(lib);
#endif
#ifdef CELAB_IE4E1_TEST_HOOK
  inflight_failure(module,f,false);inflight_failure(module,f,true);
  std::cout<<"IE4_E1_INFLIGHT_PASS 2\n";
#endif
#ifdef CELAB_IE4E2_TEST_HOOK
  for(int kind=0;kind<3;++kind)inflight_score_failure(module,f,kind);
  std::cout<<"IE4_E2_INFLIGHT_PASS 3\n";
#endif
#ifdef CELAB_IE4E3_TEST_HOOK
  for(int i=1;i<4;++i){auto generic=EvaluatorModule::native(argv[i]);for(bool invalid:{false,true})usable_during_generic(generic,f,invalid);if(i>1){auto evaluator=generic.create("{}");IE4Session inactive(*evaluator,true,f.board);need(!inactive.active(),"non-NNUE certification bypass");}}
  std::cout<<"IE4_E3_USABLE_PASS 6\n";
#endif
  std::cout<<"IE4_E0_HOST_PASS\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
