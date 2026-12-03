#pragma once
#include "ie2_state.hpp"
namespace chess_lab::detail::lpst {
#include "../evaluation/learned_pst_tables.hpp"
// Exact frozen PS5.3 table; no independent copy.
// Keep the untapered term separate: truncation must occur BEFORE adding material.
struct State {
  std::int32_t base=0,mg=0,eg=0;
  std::uint8_t phase=255;
  bool valid() const noexcept {return phase!=255;}
  int score() const noexcept {const int p=std::min(24,int(phase));return base+(p*mg+(24-p)*eg)/24;}
  bool equals(const State& b) const noexcept {return base==b.base&&mg==b.mg&&eg==b.eg&&phase==b.phase;}
};
static_assert(sizeof(State)==16);
static_assert(62*4<255);
struct Term {int base,mg,eg;};
inline constexpr auto contributions=[] {
  std::array<std::array<Term,64>,12> a{};
  for(unsigned c=0;c<12;++c)for(unsigned sq=0;sq<64;++sq){
    const unsigned k=c%6, o=c<6?sq^56:sq;const int sign=c<6?1:-1;
    const int mat=k<5?ie2::material[k]:0;
    a[c][sq]={sign*mat,sign*pst[0][k][o],sign*pst[1][k][o]};
  }return a;
}();
inline void change(State& s,unsigned code,unsigned sq,int direction){
  if(code>=12)throw std::logic_error("L-PST invalid piece");
  const auto &t=contributions[code][sq];
  s.base+=direction*t.base;s.mg+=direction*t.mg;s.eg+=direction*t.eg;
  s.phase=static_cast<std::uint8_t>(int(s.phase)+direction*ie2::phase_weight[code%6]);
}
inline void relocate(State& s,unsigned code,unsigned from,unsigned to){
  const auto &a=contributions[code][from],&b=contributions[code][to];
  s.base+=b.base-a.base;s.mg+=b.mg-a.mg;s.eg+=b.eg-a.eg;
}
inline State seed(std::span<const PieceCode,64> board){
  State s{};s.phase=0;
  for(unsigned sq=0;sq<64;++sq){unsigned c=static_cast<unsigned>(board[sq]);if(c!=12)change(s,c,sq,1);}return s;
}
inline State advance(State s,std::span<const PieceCode,64> board,NativeBinaryMove m){
  const unsigned from=m.from(),to=m.uci_to(),moving=static_cast<unsigned>(board[from]);
  if(moving>=12)throw std::logic_error("L-PST invalid moving piece");
  const bool white=moving<6;const auto kind=m.kind();
  if(kind==NativeBinaryMove::castling){
    const unsigned rf=m.raw_to(),rt=(from&~7U)|(rf>from?5U:3U);
    relocate(s,moving,from,to);relocate(s,white?3U:9U,rf,rt);
  }else if(kind==NativeBinaryMove::promotion){
    const unsigned victim=static_cast<unsigned>(board[to]);if(victim!=12)change(s,victim,to,-1);
    change(s,moving,from,-1);change(s,(white?0U:6U)+m.promotion_index()+1U,to,1);
  }else{
    const unsigned vs=kind==NativeBinaryMove::en_passant?(white?to-8:to+8):to;
    const unsigned victim=static_cast<unsigned>(board[vs]);if(victim!=12)change(s,victim,vs,-1);
    relocate(s,moving,from,to);
  }return s;
}
}
