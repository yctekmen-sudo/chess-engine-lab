#pragma once
#include "ie4_private.hpp"
#include <chess_lab/evaluation.hpp>
namespace chess_lab::detail {
class IE4Session {
  Evaluator &e;
  IE4Api api{};
  void *state=nullptr;
  bool eager_ready=false;
public:
  IE4Session(Evaluator&,bool,std::span<const PieceCode,64>);
  ~IE4Session();
  IE4Session(const IE4Session&)=delete;
  IE4Session& operator=(const IE4Session&)=delete;
  bool active() const noexcept {return state!=nullptr;}
  bool needs_snapshot(const IE4Dirty& d) const noexcept {return !eager_ready || d.pc[0]==1 || d.pc[0]==7;}
  void record(std::size_t,const IE4Dirty&,const ChessEvalPosition*);
  ChessEvalCentipawns evaluate(std::size_t,const ChessEvalPosition&);
  bool direct_ready() const noexcept {return eager_ready;}
  ChessEvalCentipawns evaluate_ready(std::size_t,Side,const ChessEvalPosition*);
};
}
