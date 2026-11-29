#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <chess_lab/position_snapshot.hpp>
#include "native_binary_move.hpp"
namespace chess_lab::detail::ie2 {
// Use the exact frozen C1 tables, not a second handwritten copy.
#include "../evaluation/material_pst_tables.hpp"
inline constexpr int material[5]={100,300,325,500,900};
inline constexpr int phase_weight[6]={0,1,1,2,4,0};
// C1's king terms are bounded by [-80,80] and [-90,90].
// Even an ABI-valid board filled with queens has at most 62*4 raw phase.
static_assert([]{for(int k=5;k<7;++k)for(int a:pst[k])for(int b:pst[k])if(a-b < -127 || a-b > 127)return false;return true;}());
static_assert(62*4<255);
struct State {
  std::int32_t base=0;
  std::int8_t mg=0, eg=0;
  std::uint8_t phase=255; // invalid until initialized; never clamp carried phase
  bool valid() const noexcept {return phase!=255;}
  int score() const noexcept {
    const int p=std::min(24,int(phase));
    return base+(p*int(mg)+(24-p)*int(eg))/24;
  }
};
static_assert(sizeof(State)==8);
// Signed precomputed contribution, identical C1 white orientation.
inline constexpr auto contribution=[] {
  std::array<std::array<int,64>,12> a{};
  for(unsigned c=0;c<12;++c) if(c%6!=5)for(unsigned sq=0;sq<64;++sq)
    a[c][sq]=(c<6?1:-1)*(material[c%6]+pst[c%6][c<6?sq^56:sq]);
  return a;
}();
inline void change(State& s,unsigned code,unsigned sq,int direction) {
  if(code>=12)throw std::logic_error("IE2 invalid piece");
  if(code%6==5) {
    const int sign=(code<6?1:-1)*direction;
    const unsigned oriented=code<6?sq^56:sq;
    s.mg=static_cast<std::int8_t>(int(s.mg)+sign*pst[5][oriented]);
    s.eg=static_cast<std::int8_t>(int(s.eg)+sign*pst[6][oriented]);
  } else {
    s.base+=direction*contribution[code][sq];
    s.phase=static_cast<std::uint8_t>(int(s.phase)+direction*phase_weight[code%6]);
  }
}
inline State seed(std::span<const PieceCode,64> board) {
  State s{};s.phase=0;
  for(unsigned sq=0;sq<64;++sq) {
    const auto code=static_cast<unsigned>(board[sq]);
    if(code!=12)change(s,code,sq,1);
  }
  return s;
}
inline State advance(State s,std::span<const PieceCode,64> board,NativeBinaryMove m) {
  const unsigned from=m.from(),to=m.uci_to();
  const unsigned moving=static_cast<unsigned>(board[from]);
  if(moving>=12)throw std::logic_error("IE2 invalid moving piece");
  const bool white=moving<6;
  const auto kind=m.kind();
  if(kind==NativeBinaryMove::castling) {
    const unsigned rook_from=m.raw_to(),rook_to=(from&~7U)|(rook_from>from?5U:3U);
    change(s,moving,from,-1);change(s,moving,to,1);
    const unsigned rook=white?3U:9U;
    change(s,rook,rook_from,-1);change(s,rook,rook_to,1);
  } else if(kind==NativeBinaryMove::promotion || kind==NativeBinaryMove::en_passant || board[to]!=PieceCode::empty) {
    const unsigned victim_sq=kind==NativeBinaryMove::en_passant?(white?to-8:to+8):to;
    const unsigned victim=static_cast<unsigned>(board[victim_sq]);
    if(victim!=12)change(s,victim,victim_sq,-1);
    change(s,moving,from,-1);
    const unsigned placed=kind==NativeBinaryMove::promotion?(white?0U:6U)+m.promotion_index()+1U:moving;
    change(s,placed,to,1);
  } else if(moving%6==5) {
    change(s,moving,from,-1);change(s,moving,to,1);
  } else {
    // Ordinary non-king quiet move: two table reads and one signed delta.
    s.base+=contribution[moving][to]-contribution[moving][from];
  }
  return s;
}
} // namespace chess_lab::detail::ie2
