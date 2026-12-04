#pragma once
#include "../evaluation/ie4_private.hpp"
#include "native_binary_move.hpp"
#include <chess_lab/position_snapshot.hpp>
#include <span>
#include <stdexcept>
namespace chess_lab::detail {
inline IE4Dirty ie4_dirty(std::span<const PieceCode,64> board,NativeBinaryMove m) {
  IE4Dirty d;
  constexpr int codes[]={6,5,4,3,2,1,12,11,10,9,8,7};
  auto add=[&](unsigned code,unsigned from,unsigned to){
    if(code>=12 || d.count>=3 || from>64 || to>64)throw std::logic_error("IE4 invalid dirty piece");
    const auto i=d.count++;d.pc[i]=codes[code];d.from[i]=int(from);d.to[i]=int(to);
  };
  const unsigned from=m.from(),to=m.uci_to(),moving=static_cast<unsigned>(board[from]);
  if(moving>=12)throw std::logic_error("IE4 invalid moving piece");
  const bool white=moving<6;
  const auto kind=m.kind();
  if(kind==NativeBinaryMove::castling) {
    const unsigned rook_from=m.raw_to(),rook_to=(from&~7U)|(rook_from>from?5U:3U);
    add(moving,from,to); // king MUST be entry zero (upstream reset test)
    add(white?3U:9U,rook_from,rook_to);
  } else {
    if(kind==NativeBinaryMove::promotion) {
      add(moving,from,64);
      add((white?0U:6U)+m.promotion_index()+1U,64,to);
    } else add(moving,from,to);
    const unsigned victim_sq=kind==NativeBinaryMove::en_passant?(white?to-8:to+8):to;
    const unsigned victim=static_cast<unsigned>(board[victim_sq]);
    if(victim!=12)add(victim,victim_sq,64);
  }
  return d;
}
}
