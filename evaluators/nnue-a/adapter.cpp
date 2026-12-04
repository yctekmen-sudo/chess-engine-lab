#include <chess_lab/chess_eval_abi_v2.h>
#include "snapshot.hpp"
#define DLL_EXPORT
#include "nnue.h"
#undef DLL_EXPORT
#include <bit>
#include <cstring>
#include <mutex>
#include <new>
#include <string_view>
#include <cstdlib>
extern "C" bool celab_load_network(const char*);
#ifndef NET_ID
#error NET_ID required
#endif
namespace {
constexpr char info_json[] = "{\"module_id\":\"org.chesslab.experimental.e3.nnueprobe\",\"display_name\":\"NNUE Probe HalfKP\",\"module_version\":\"1.0.0\",\"description\":\"Fixed network " NET_ID "\",\"parameter_schema_version\":1,\"required_snapshot_major\":1,\"minimum_snapshot_minor\":0,\"score_units\":\"centipawns\"}";
constexpr char schema_json[] = R"({"schema_version":1,"type":"object","properties":{},"additionalProperties":false})";
std::mutex lock; bool loaded=false;
ChessEvalStatus ret(ChessEvalStatus s,const char* m,char* e,uint64_t n){if(n&&!e)return CHESS_EVAL_INVALID_ARGUMENT;if(n){auto l=std::strlen(m);if(l>=n)l=n-1;std::memcpy(e,m,l);e[l]=0;}return s;}
ChessEvalStatus json(const char* v,char* o,uint64_t n,uint64_t* r,char* e,uint64_t en){if(!r||(!o&&n)||(!e&&en))return ret(1,"bad buffer",e,en);*r=std::strlen(v)+1;if(!o&&!n)return ret(0,"",e,en);if(n<*r)return ret(7,"short buffer",e,en);std::memcpy(o,v,*r);return ret(0,"",e,en);}
ChessEvalStatus info(char* o,uint64_t n,uint64_t* r,char* e,uint64_t en){return json(info_json,o,n,r,e,en);}
ChessEvalStatus schema(char* o,uint64_t n,uint64_t* r,char* e,uint64_t en){return json(schema_json,o,n,r,e,en);}
ChessEvalStatus create(const char* c,uint64_t n,ChessEvalHandle* h,char* e,uint64_t en){if(h)*h=nullptr;if(!c||!h||(!e&&en))return ret(1,"bad create",e,en);if(std::string_view(c,n)!="{}")return ret(4,"only {} supported",e,en);try{std::lock_guard<std::mutex> g(lock);if(!loaded){const char* p=NET_PATH;if(!celab_load_network(p))return ret(4,"network missing or incompatible",e,en);loaded=true;}*h=new int(1);return ret(0,"",e,en);}catch(const std::bad_alloc&){return ret(5,"allocation failure",e,en);}catch(...){return ret(6,"initialization failure",e,en);}}
ChessEvalStatus config(ChessEvalHandle h,char* o,uint64_t n,uint64_t* r,char* e,uint64_t en){if(!h)return ret(1,"null instance",e,en);return json("{}",o,n,r,e,en);}
ChessEvalStatus evaluate(ChessEvalHandle h,const ChessEvalPosition* p,ChessEvalCentipawns* score,char* e,uint64_t en){if(!h||!p||!score||(!e&&en))return ret(1,"bad evaluation",e,en);auto s=chess_lab::eval_detail::validate(*p);if(s)return ret(s,"invalid snapshot",e,en);int count=0;for(auto b:p->bitboards)count+=std::popcount(b);if(count>32)return ret(1,"too many pieces for HalfKP",e,en);int pcs[33]={1,7},sq[33]={int(std::countr_zero(p->bitboards[5])),int(std::countr_zero(p->bitboards[11]))};constexpr int codes[]={6,5,4,3,2,1,12,11,10,9,8,7};int j=2;for(int i=0;i<12;i++){if(i==5||i==11)continue;auto b=p->bitboards[i];while(b){pcs[j]=codes[i];sq[j++]=int(std::countr_zero(b));b&=b-1;}}int v=nnue_evaluate(int(p->side_to_move),pcs,sq);int64_t w=p->side_to_move?-int64_t(v):int64_t(v);if(w<CHESS_EVAL_CP_MIN||w>CHESS_EVAL_CP_MAX)return ret(6,"score out of range",e,en);*score=int32_t(w);return ret(0,"",e,en);}
void destroy(ChessEvalHandle h){delete static_cast<int*>(h);}
}
extern "C" CHESS_EVAL_EXPORT ChessEvalStatus CHESS_EVAL_CALL chess_evaluator_get_api(uint64_t a,uint64_t b,void* o,uint64_t n,char* e,uint64_t en){if(!o||(!e&&en))return ret(1,"bad API buffer",e,en);if(a!=2||b!=0)return ret(2,"ABI mismatch",e,en);if(n<sizeof(ChessEvalApi))return ret(7,"short API buffer",e,en);ChessEvalApi api{};api.struct_size=sizeof api;api.abi_major=2;api.get_module_info_json=info;api.get_parameter_schema_json=schema;api.create_evaluator=create;api.get_effective_configuration_json=config;api.evaluate=evaluate;api.destroy_evaluator=destroy;std::memcpy(o,&api,sizeof api);return ret(0,"",e,en);}


// Certified eager NNUE state, private to each traversal.
#include "ie4_private.hpp"
#include <array>
#include <cstdio>
#include "parent_seed.hpp"
extern "C" void celab_ie4_refresh(int player,int* pcs,int* sq,NNUEdata* frame);
extern "C" bool celab_ie4_update(int player,int* pcs,int* sq,NNUEdata* frame,NNUEdata* parent);
namespace {
struct IE4Stack {
  std::array<NNUEdata,66> frames{};
  bool verify=false;
  bool root_ready=false;
  int root_player=0;
  std::array<std::array<int,2>,66> kings{};
  // Diagnostic only; no writes during ordinary inference.
  uint64_t records=0, king_updates=0, root_seeds=0, snapshots=0;
  uint64_t accumulator_checks=0, direct_requests=0, snapshot_requests=0;
};
void* CHESS_EVAL_CALL ie4_create(int32_t verify) {
  if(verify!=0 && verify!=1)return nullptr;
  try {
    std::lock_guard<std::mutex> guard(lock);
    if(!loaded)return nullptr;
    auto *s=new IE4Stack;
    s->verify=verify!=0;
    return s;
  } catch(...) {return nullptr;}
}
void CHESS_EVAL_CALL ie4_destroy(void* state) {
  auto *s=static_cast<IE4Stack*>(state);
  if(s&&s->verify) {
    std::fprintf(stderr,"CELAB_IE4 records=%llu eager_king_updates=%llu eager_root_seeds=%llu eager_snapshots=%llu eager_accumulator_checks=%llu direct_requests=%llu snapshot_requests=%llu state_bytes=%zu\n",
      (unsigned long long)s->records,(unsigned long long)s->king_updates,
      (unsigned long long)s->root_seeds,(unsigned long long)s->snapshots,
      (unsigned long long)s->accumulator_checks,(unsigned long long)s->direct_requests,
      (unsigned long long)s->snapshot_requests,sizeof(IE4Stack));
    std::fflush(stderr);
  }
  delete s;
}
// Full piece arrays only for root initialization or a moving king. For a
// non-king dirty list Probe reads only the king squares and changed features.
inline bool ie4_inputs(const ChessEvalPosition& p,int* pcs,int* sq){
  if(chess_lab::eval_detail::validate(p)!=0)return false;
  int count=0;for(auto b:p.bitboards)count+=std::popcount(b);if(count>32)return false;
  pcs[0]=1;pcs[1]=7;sq[0]=int(std::countr_zero(p.bitboards[5]));sq[1]=int(std::countr_zero(p.bitboards[11]));
  constexpr int codes[]={6,5,4,3,2,1,12,11,10,9,8,7};int j=2;
  for(int i=0;i<12;i++){if(i==5||i==11)continue;auto b=p.bitboards[i];while(b){pcs[j]=codes[i];sq[j++]=int(std::countr_zero(b));b&=b-1;}}
  pcs[j]=0;sq[j]=0;return true;
}
ChessEvalStatus CHESS_EVAL_CALL ie4_record(void* state,uint32_t ply,const IE4Dirty* d,const ChessEvalPosition* p) {
  if(!state||!d||!ply||ply>=66||d->count<1||d->count>3)return CHESS_EVAL_INVALID_ARGUMENT;
  for(int i=0;i<d->count;++i)if(d->pc[i]<1||d->pc[i]>12||d->from[i]<0||d->from[i]>64||d->to[i]<0||d->to[i]>64||(d->from[i]==64&&d->to[i]==64))return CHESS_EVAL_INVALID_ARGUMENT;
  auto &s=*static_cast<IE4Stack*>(state);auto &f=s.frames[ply];
  f.accumulator.computedAccumulation=0;
  f.dirtyPiece.dirtyNum=d->count;
  for(int i=0;i<d->count;++i){f.dirtyPiece.pc[i]=d->pc[i];f.dirtyPiece.from[i]=d->from[i];f.dirtyPiece.to[i]=d->to[i];}
  const bool king=d->pc[0]==1||d->pc[0]==7;
  if(bool(p)!=(!s.root_ready||king))return CHESS_EVAL_INVALID_STATE;
  // Only these two king slots are used on the non-refresh route. Full arrays
  // are populated before any path that may refresh a perspective.
  int pcs[33]{1,7},sq[33]{};
  if(p){if(!ie4_inputs(*p,pcs,sq))return CHESS_EVAL_INVALID_ARGUMENT;if(s.verify)++s.snapshots;}
  if(!s.root_ready){
    if(ply!=1)return CHESS_EVAL_INVALID_STATE;
    int pp[33]{},ps[33]{};
    if(!ie4_parent_arrays(pcs,sq,*d,pp,ps))return CHESS_EVAL_INVALID_STATE;
    s.kings[0]={ps[0],ps[1]};s.root_player=1-int(p->side_to_move);
    if(!s.frames[0].accumulator.computedAccumulation){
      celab_ie4_refresh(s.root_player,pp,ps,&s.frames[0]);if(s.verify)++s.root_seeds;
    }
    s.root_ready=true;
  }
  s.kings[ply]=s.kings[ply-1];
  if(king){const int c=d->pc[0]==1?0:1;if(s.kings[ply][c]!=d->from[0]||d->to[0]>=64)return CHESS_EVAL_INVALID_STATE;s.kings[ply][c]=d->to[0];}
  if(p){if(sq[0]!=s.kings[ply][0]||sq[1]!=s.kings[ply][1]||int(p->side_to_move)!=(s.root_player^int(ply&1)))return CHESS_EVAL_INVALID_STATE;}
  else{sq[0]=s.kings[ply][0];sq[1]=s.kings[ply][1];}
  auto &parent=s.frames[ply-1];
  if(!parent.accumulator.computedAccumulation||!celab_ie4_update(s.root_player^int(ply&1),pcs,sq,&f,&parent)||!f.accumulator.computedAccumulation)return CHESS_EVAL_INVALID_STATE;
  if(s.verify){++s.records;if(king)++s.king_updates;}
  return CHESS_EVAL_OK;
}
ChessEvalStatus CHESS_EVAL_CALL ie4_eval(void* state,uint32_t ply,const ChessEvalPosition* p,ChessEvalCentipawns* score,char* e,uint64_t en) {
  if(!state||ply>=66||!p||!score||(!e&&en))return ret(1,"bad IE4 evaluation",e,en);
  auto status=chess_lab::eval_detail::validate(*p);if(status)return ret(status,"invalid IE4 snapshot",e,en);
  int count=0;for(auto b:p->bitboards)count+=std::popcount(b);if(count>32)return ret(1,"too many pieces for HalfKP",e,en);
  int pcs[33]={1,7},sq[33]={int(std::countr_zero(p->bitboards[5])),int(std::countr_zero(p->bitboards[11]))};
  constexpr int codes[]={6,5,4,3,2,1,12,11,10,9,8,7};int j=2;
  for(int i=0;i<12;i++){if(i==5||i==11)continue;auto b=p->bitboards[i];while(b){pcs[j]=codes[i];sq[j++]=int(std::countr_zero(b));b&=b-1;}}
  auto &s=*static_cast<IE4Stack*>(state);
  NNUEdata* f[3]={&s.frames[ply],ply?&s.frames[ply-1]:nullptr,ply>=2?&s.frames[ply-2]:nullptr};
  if(ply && (!s.root_ready || !f[0]->accumulator.computedAccumulation || sq[0]!=s.kings[ply][0] || sq[1]!=s.kings[ply][1] || int(p->side_to_move)!=(s.root_player^int(ply&1))))return ret(6,"missing eager accumulator",e,en);
  int v=nnue_evaluate_incremental(int(p->side_to_move),pcs,sq,f);
  if(s.verify){
    ++s.snapshot_requests;
    NNUEdata oracle{};
    celab_ie4_refresh(int(p->side_to_move),pcs,sq,&oracle);
    if(std::memcmp(oracle.accumulator.accumulation,f[0]->accumulator.accumulation,sizeof(oracle.accumulator.accumulation))!=0)return ret(6,"IE4 eager accumulator mismatch",e,en);
    ++s.accumulator_checks;
  }
  int64_t w=p->side_to_move?-int64_t(v):int64_t(v);if(w<CHESS_EVAL_CP_MIN||w>CHESS_EVAL_CP_MAX)return ret(6,"IE4 score out of range",e,en);
  *score=int32_t(w);return ret(0,"",e,en);
}

// A ready frame is sufficient for the pinned Probe's forward pass. Its
// transform() calls update_accumulator(), which returns immediately for a
// computed frame, before accessing the position's pieces or squares.
// The generic snapshot interface never uses this route.
ChessEvalStatus CHESS_EVAL_CALL ie4_eval_ready(void* state,uint32_t ply,uint32_t player,const ChessEvalPosition* oracle_position,ChessEvalCentipawns* score,char* e,uint64_t en) {
  if(!state||!ply||ply>=66||player>1||!score||(!e&&en))return ret(1,"bad IE4 ready evaluation",e,en);
  auto &s=*static_cast<IE4Stack*>(state);
  auto &frame=s.frames[ply];
  if(!s.root_ready||!frame.accumulator.computedAccumulation||int(player)!=(s.root_player^int(ply&1)))return ret(6,"missing or incompatible IE4 ready accumulator",e,en);
  if(bool(oracle_position)!=s.verify)return ret(6,"IE4 ready verification snapshot mismatch",e,en);
  if(s.verify){
    int pcs[33]{},sq[33]{};
    if(!ie4_inputs(*oracle_position,pcs,sq)||oracle_position->side_to_move!=player||sq[0]!=s.kings[ply][0]||sq[1]!=s.kings[ply][1])return ret(6,"invalid IE4 ready verification position",e,en);
    NNUEdata oracle{};
    celab_ie4_refresh(int(player),pcs,sq,&oracle);
    if(std::memcmp(oracle.accumulator.accumulation,frame.accumulator.accumulation,sizeof(oracle.accumulator.accumulation))!=0)return ret(6,"IE4 ready accumulator mismatch",e,en);
    ++s.accumulator_checks;
    ++s.direct_requests;
  }
  NNUEdata* frames[3]={&frame,nullptr,nullptr};
  // Null piece arrays are intentionally private to this exact pinned build.
  // The computed flag above prevents both incremental update and refresh.
  int v=nnue_evaluate_incremental(int(player),nullptr,nullptr,frames);
  int64_t w=player?-int64_t(v):int64_t(v);
  if(w<CHESS_EVAL_CP_MIN||w>CHESS_EVAL_CP_MAX)return ret(6,"IE4 ready score out of range",e,en);
  *score=int32_t(w);return ret(0,"",e,en);
}

}
extern "C" CHESS_EVAL_EXPORT ChessEvalStatus CHESS_EVAL_CALL celab_ie4_get_api(uint32_t version,IE4Api* out,uint64_t size) {
  if(version!=6||!out||size!=sizeof(IE4Api))return CHESS_EVAL_INVALID_ARGUMENT;
  *out={ie4_create,ie4_destroy,ie4_record,ie4_eval,ie4_eval_ready};return CHESS_EVAL_OK;
}
