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
