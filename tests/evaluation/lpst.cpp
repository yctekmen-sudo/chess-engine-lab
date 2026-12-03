#include <chess_lab/evaluation.hpp>
#include "q_pruning_policy.hpp"
#include "lpst_state.hpp"
#include <cstring>
#include <iostream>
#include <stdexcept>
using namespace chess_lab;
namespace {
void check(bool b,const char* msg){if(!b)throw std::runtime_error(msg);}
void policy(const EvaluationIdentity &id,unsigned n){
  const auto p=detail::q_pruning_policy(id);
  check(p.id==n && p.see_enabled==(n!=0) && p.delta_enabled==(n!=0) && p.see_cutoff_cp==0 && p.delta_margin_cp==0,"L-PST policy mismatch");
}
struct Fixture { uint64_t bitboards[12]; int cp; };
#include "lpst_fixtures.hpp"
}
int main(int argc,char**argv){try{
  check(argc==2,"expected L-PST native library path");
  auto m=EvaluatorModule::native(argv[1]);auto e=m.create("{}");
  const auto &id=e->identity();
  check(id.module_id=="org.chesslab.experimental.r8strength.h53-n05-q10-k20" && id.module_version=="1.0.0" && id.abi_major==2 && id.canonical_configuration=="{}","identity");
  policy(id,18);check(detail::incremental_evaluator_kind(*e)==6,"missing L-PST incremental identity");
  auto x=id;x.module_version="2.0.0";policy(x,0);x=id;x.abi_major=1;policy(x,0);x=id;x.canonical_configuration="{\"unknown\":1}";policy(x,0);x=id;x.module_id="L-PST";policy(x,0);
  bool rejected=false;try{(void)m.create("{\"unknown\":1}");}catch(const std::exception&){rejected=true;}check(rejected,"invalid configuration accepted");
  unsigned n=0;
  for(const auto &f:fixtures){
    ChessEvalPosition p{};p.struct_size=sizeof p;p.schema_major=1;p.en_passant_square=CHESS_EVAL_EP_NONE;p.fullmove_number=1;
    std::memcpy(p.bitboards,f.bitboards,sizeof p.bitboards);
    auto board=empty_piece_squares();
    for(unsigned k=0;k<12;++k)for(unsigned sq=0;sq<64;++sq)if(f.bitboards[k]&(uint64_t{1}<<sq))board[sq]=static_cast<PieceCode>(k);
    check(detail::lpst::seed(board).score()==f.cp,"incremental golden score mismatch");
    auto before=p;check(e->evaluate(p)==f.cp,"golden score mismatch");check(std::memcmp(&p,&before,sizeof p)==0,"snapshot mutated");
    p.side_to_move=1;check(e->evaluate(p)==f.cp,"side to move dependence");
    for(unsigned k=0;k<12;++k){uint64_t b=0;for(unsigned sq=0;sq<64;++sq)if(f.bitboards[(k+6)%12]&(uint64_t{1}<<sq))b|=uint64_t{1}<<(sq^56);p.bitboards[k]=b;}
    check(e->evaluate(p)==-f.cp,"color antisymmetry");n+=3;
  }
  std::cout<<"L-PST golden ABI checks: "<<n<<"; policy and identity passed\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
