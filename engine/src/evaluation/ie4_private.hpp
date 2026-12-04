#pragma once
// Certified native NNUE private protocol. Never part of the public evaluator ABI.
#include <chess_lab/chess_eval_abi_v2.h>
#include <cstdint>
struct IE4Dirty { int32_t count=0, pc[3]{}, from[3]{}, to[3]{}; };
struct IE4Api {
  void* (CHESS_EVAL_CALL *create)(int32_t);
  void (CHESS_EVAL_CALL *destroy)(void*);
  ChessEvalStatus (CHESS_EVAL_CALL *record)(void*,uint32_t,const IE4Dirty*,const ChessEvalPosition*);
  ChessEvalStatus (CHESS_EVAL_CALL *eval)(void*,uint32_t,const ChessEvalPosition*,ChessEvalCentipawns*,char*,uint64_t);
  ChessEvalStatus (CHESS_EVAL_CALL *eval_ready)(void*,uint32_t,uint32_t,const ChessEvalPosition*,ChessEvalCentipawns*,char*,uint64_t);
};
using IE4GetApi=ChessEvalStatus (CHESS_EVAL_CALL *)(uint32_t,IE4Api*,uint64_t);
