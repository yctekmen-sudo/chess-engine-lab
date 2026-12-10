#include "packed_pv.hpp"
#include "compact_uci_text.hpp"
#include "native_search_move.hpp"
#include "transposition_table_internal.hpp"
#include "audit_ttg.hpp"
#include "history_duplicates.hpp"
#include "repeated_claim_targets.hpp"
#include "persistent_ordering.hpp"
#include "q_pruning_policy.hpp"
#include "../native_move_batch.hpp"
#include "../evaluation/native_eval_snapshot.hpp"
#include "../evaluation/ie4_session.hpp"
#include "ie4_delta.hpp"
#include "../native_undo_fastpath.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <chess_lab/search.hpp>
#include <cmath>
#include <bit>
#include <span>
#include <limits>
#include <cstdlib>
#include <type_traits>
#include <charconv>
#include "ie2_state.hpp"
#include "lpst_state.hpp"
#include <memory>
#include <string_view>

namespace chess_lab {
static_assert(std::is_trivially_copyable_v<SearchScore>);
// Native adapter identification; synthetic adapters retain custom status and clock semantics.
bool native_chess_core(const ChessCore &) noexcept;
std::size_t native_legal_move_count(const ChessCore &, const Position &);
bool native_has_any_legal_move(const ChessCore &, const Position &);
namespace {
// SearchScore is a White-perspective integer centipawn domain.
// Only narrow a finite incumbent that is the actual active bound. Never
// manufacture a mate-distance successor/predecessor or an infinite score.
bool s21_scout_window(bool white, SearchScore incumbent,
                      std::optional<SearchScore> &alpha,
                      std::optional<SearchScore> &beta) {
  if (incumbent.kind() != SearchScore::Kind::finite) return false;
  const auto &bound = white ? alpha : beta;
  if (!bound || *bound != incumbent) return false;
  const auto cp = incumbent.value();
  if (white ? cp == finite_limit : cp == -finite_limit) return false;
  const auto edge = SearchScore::finite(cp + (white ? 1 : -1));
  if (white) {
    if (beta && edge >= *beta) return false;
    beta = edge;
  } else {
    if (alpha && edge <= *alpha) return false;
    alpha = edge;
  }
  return true;
}
// T1.3a experimental controls. 0=unchanged, 1=defer ordering to after TT,
// 2=add native positive-depth batch materialization deferral.
int t13a_mode() noexcept {
  static const int mode = []() noexcept {
    const char *value = std::getenv("CELAB_T13A_MODE");
    return value && (value[0]=='0' || value[0]=='1' || value[0]=='2') && value[1]=='\0'
        ? int(value[0]-'0') : 2;
  }();
  return mode;
}
// S3.1 experimental process-start control; candidate defaults on.
bool s31_lmr_enabled() noexcept {
  static const bool enabled=[]() noexcept {
    const char *v=std::getenv("CELAB_S31_LMR");
    return !(v && v[0]=='0' && v[1]=='\0');
  }();
  return enabled;
}
constexpr bool s31_diagnostics = false;
// S3.2B: remaining parent depth and one-based move index.
constexpr int s32_reduction(int depth, std::size_t index) noexcept {
  if (depth < 3 || index < 4) return 0;
  if ((depth >= 13 && index >= 8) || (depth >= 9 && index >= 16)) return 3;
  if (depth >= 9 || (depth >= 6 && index >= 8)) return 2;
  return 1;
}
static_assert(s32_reduction(2,100)==0 && s32_reduction(13,3)==0);
static_assert(s32_reduction(3,4)==1 && s32_reduction(5,16)==1);
static_assert(s32_reduction(6,7)==1 && s32_reduction(6,8)==2);
static_assert(s32_reduction(8,16)==2 && s32_reduction(9,4)==2);
static_assert(s32_reduction(9,16)==3 && s32_reduction(13,8)==3);
bool s32_enabled() noexcept {
  static const bool enabled=[]() noexcept {
    const char *v=std::getenv("CELAB_S32_DYNAMIC");
    return !(v && v[0]=='0' && v[1]=='\0');
  }();
  return enabled;
}
struct T13aCounts {
  std::uint64_t lazy_prepared=0, lazy_expanded=0, early_probes=0,
      early_exact_returns=0, early_bound_returns=0, early_nonreturns=0,
      deferred_order_nodes=0, order_skipped_returns=0;
};
thread_local T13aCounts t13a_counts;
struct OrderedMove {
  detail::SearchMoveIdentity text;
  std::unique_ptr<Move> move;
  bool pawn_move = false;
  bool capture = false;
  bool legal_ep = false;
  bool claim_threefold = false;
  bool claim_fifty = false;
  std::uint16_t native_ordinal = 0;
  const Move &executable() const {
    if (!move) throw std::logic_error("batch member requires certified materialization");
    return *move;
  }
};
static_assert(sizeof(OrderedMove) <= 24, "B4.1 search move records must remain compact");

// S4.1a: private per-iterative-search history, no UCI strings or global sorting.
struct S41History {
  std::array<std::uint16_t,8192> scores{};
  // Rewards can raise this bound; penalties deliberately never lower it.
  // A stale upper bound may cost a scan but cannot hide a better move.
  std::array<std::uint16_t,2> upper_bounds{};
  unsigned upper_bound(bool white) const noexcept { return upper_bounds[white?0U:1U]; }
  static constexpr unsigned key(bool white,unsigned from,unsigned to) noexcept {
    return (white?0U:4096U)+64U*from+to;
  }
  unsigned score(bool white,unsigned from,unsigned to) const noexcept {
    return scores[key(white,from,to)];
  }
  void reward(bool white,unsigned from,unsigned to,int depth) noexcept {
    auto &v=scores[key(white,from,to)];
    const auto d=static_cast<unsigned>(std::min(64,std::max(1,depth)));
    v=static_cast<std::uint16_t>(std::min(65535U,unsigned(v)+d*d));
    auto &bound=upper_bounds[white?0U:1U];
    bound=std::max(bound,v);
  }
  bool penalize(bool white,unsigned from,unsigned to,unsigned bonus) noexcept {
    auto &v=scores[key(white,from,to)];
    if(!v)return false;
    v=static_cast<std::uint16_t>(unsigned(v)>bonus?unsigned(v)-bonus:0U);
    return true;
  }
};
static_assert(sizeof(S41History)==16388);

inline bool s41_quiet(const OrderedMove &m) noexcept {
  return m.text.native() && !m.capture && !m.legal_ep && !m.claim_threefold && !m.claim_fifty &&
    m.text.native_move().kind()!=detail::NativeBinaryMove::promotion;
}
inline std::size_t s41_choose(const S41History &history,bool white,
                              const std::vector<OrderedMove> &moves) noexcept {
  const auto bound=history.upper_bound(white);
  if(bound==0)return moves.size();
  unsigned highest=0;std::size_t chosen=moves.size();
  for(std::size_t j=0;j<moves.size();++j) {
    const auto &m=moves[j];
    if(!s41_quiet(m))continue;
    const auto h=history.score(white,m.text.from(),m.text.to());
    if(h>highest){highest=h;chosen=j;if(h==bound)break;}
  }
  return chosen;
}



// S4.2b: only the already-searched prefix of the final ordered move list.
// Called only on the existing improving, real quiet cutoff reward path.
inline void s42b_penalize_prior(S41History &history,bool white,
                                const std::vector<OrderedMove> &moves,
                                std::size_t cutoff,int depth,
                                std::uint64_t *attempts=nullptr,
                                std::uint64_t *changes=nullptr) noexcept {
  const auto d=static_cast<unsigned>(std::min(64,std::max(1,depth)));
  const auto bonus=std::max(1U,(d*d)/4U);
  for(std::size_t j=0;j<cutoff;++j) {
    const auto &m=moves[j];
    if(!s41_quiet(m))continue;
    const bool changed=history.penalize(white,m.text.from(),m.text.to(),bonus);
    if(attempts)++*attempts;
    if(changes && changed)++*changes;
  }
}

// Accepted S1.7a generator: lazy tactical generation including quiet promotions.
constexpr unsigned s17a_mode() noexcept { return 3U; }
constexpr bool s17a_lazy() noexcept {return true;}
constexpr bool s17a_include_quiet_promotion() noexcept {return true;}
#if defined(CHESS_LAB_S1_DIAGNOSTICS) && CHESS_LAB_S1_DIAGNOSTICS
bool s17a_trace() noexcept {
  static const bool v=[]() noexcept {const char* e=std::getenv("CELAB_S17A_TRACE");
    return e && e[0]=='1' && e[1]=='\0';}();
  return v;
}
#else
constexpr bool s17a_trace() noexcept { return false; }
#endif

// Production S1: accepted policy is fixed; the process-local QS opt-out is
// retained for the fixed-depth compatibility oracle and controlled benchmarks.
// Process-local opt-out; default is selected by the supported CMake option.
#ifndef CHESS_LAB_QUIESCENCE_DEFAULT
#define CHESS_LAB_QUIESCENCE_DEFAULT 1
#endif
bool s11_quiescence_enabled() noexcept {
  static const bool enabled=[]() noexcept {
    const char *v=std::getenv("CELAB_S1_QUIESCENCE");
    if(v && v[0]=='0' && v[1]=='\0')return false;
    if(v && v[0]=='1' && v[1]=='\0')return true;
    return CHESS_LAB_QUIESCENCE_DEFAULT != 0;
  }();
  return enabled;
}
bool s11_see_order_enabled() noexcept { return s11_quiescence_enabled(); }
#if defined(CHESS_LAB_S1_DIAGNOSTICS) && CHESS_LAB_S1_DIAGNOSTICS
bool s11_trace_enabled() noexcept {
  static const bool enabled = [] { const char *v=std::getenv("CELAB_S11_TRACE");
    return v && v[0]=='1' && v[1]=='\0'; }();
  return enabled;
}
#else
constexpr bool s11_trace_enabled() noexcept { return false; }
#endif
// Default material centipawns; used only for tactical ordering/pruning.
int s11_piece_kind(PieceCode p) noexcept {
  switch (p) {
    case PieceCode::white_pawn: case PieceCode::black_pawn: return 1;
    case PieceCode::white_knight: case PieceCode::black_knight: return 2;
    case PieceCode::white_bishop: case PieceCode::black_bishop: return 3;
    case PieceCode::white_rook: case PieceCode::black_rook: return 4;
    case PieceCode::white_queen: case PieceCode::black_queen: return 5;
    case PieceCode::white_king: case PieceCode::black_king: return 6;
    case PieceCode::empty: return 0;
  }
  return 0;
}
bool s11_white_piece(PieceCode p) noexcept {
  return p==PieceCode::white_pawn||p==PieceCode::white_knight||
    p==PieceCode::white_bishop||p==PieceCode::white_rook||
    p==PieceCode::white_queen||p==PieceCode::white_king;
}
int s11_value(PieceCode p) noexcept {
  constexpr int values[7]={0,100,300,325,500,900,10000};
  return values[s11_piece_kind(p)];
}
PieceCode s11_promotion(bool white, char suffix) noexcept {
  switch(suffix) {
    case 'n': return white?PieceCode::white_knight:PieceCode::black_knight;
    case 'b': return white?PieceCode::white_bishop:PieceCode::black_bishop;
    case 'r': return white?PieceCode::white_rook:PieceCode::black_rook;
    default: return white?PieceCode::white_queen:PieceCode::black_queen;
  }
}
// Board-local attack and king-safety tests; no ChessCore adapter assumptions.
// Re-evaluate rays after each recapture to recognize x-ray discoveries.
bool s11_attacks(const std::array<PieceCode,64> &b, int from, int to) noexcept {
  const auto p=b[from];const int kind=s11_piece_kind(p);
  if (!kind || from==to) return false;
  const int dx=to%8-from%8,dy=to/8-from/8;
  const int ax=std::abs(dx),ay=std::abs(dy);
  if (kind==1) return ax==1 && dy==(s11_white_piece(p)?1:-1);
  if (kind==2) return (ax==1&&ay==2)||(ax==2&&ay==1);
  if (kind==6) return ax<=1&&ay<=1;
  const bool diag=ax==ay,straight=(dx==0||dy==0);
  if (!((kind==3&&diag)||(kind==4&&straight)||
        (kind==5&&(diag||straight)))) return false;
  const int sx=(dx>0)-(dx<0),sy=(dy>0)-(dy<0);
  int x=from%8+sx,y=from/8+sy;
  while (x!=to%8||y!=to/8) {
    if(b[y*8+x]!=PieceCode::empty)return false;
    x+=sx;y+=sy;
  }
  return true;
}
bool s11_attacked(const std::array<PieceCode,64> &b, int target,
                  bool by_white) noexcept {
  for (int i=0;i<64;++i)
    if(b[i]!=PieceCode::empty&&s11_white_piece(b[i])==by_white&&
       s11_attacks(b,i,target))return true;
  return false;
}
int s11_king_square(const std::array<PieceCode,64> &b,bool white) noexcept {
  const auto king=white?PieceCode::white_king:PieceCode::black_king;
  for(int i=0;i<64;++i)if(b[i]==king)return i;
  return -1;
}
// LVA SEE with legal recaptures: pinned movers and unsafe king captures are
// excluded, while discovered sliders and EP/promotion effects are modeled.
// As with standard LVA SEE, this is *not* a proof about all chess tactics.
// Trace-only SEE recapture-step instrumentation. This pointer is null
// during normal performance runs. Count the original candidate separately
// via s11_see_calls; this tracks subsequent hypothetical recaptures only.
thread_local std::uint64_t *s15_see_step_sink=nullptr;
int s11_recapture(std::array<PieceCode,64> &b,int target,bool white,
                  int remaining) noexcept {
  if(remaining==0 || s11_piece_kind(b[target])==6)return 0;
  int from=-1,attacker_value=99999;
  for(int i=0;i<64;++i) {
    const auto moving=b[i];
    if(moving==PieceCode::empty||s11_white_piece(moving)!=white||
       !s11_attacks(b,i,target))continue;
    const auto captured=b[target];
    const bool promoting=s11_piece_kind(moving)==1 &&
        target/8==(white?7:0);
    const auto placed=promoting?s11_promotion(white,'q'):moving;
    b[i]=PieceCode::empty;b[target]=placed;
    const int king=s11_king_square(b,white);
    const bool legal=king>=0 && !s11_attacked(b,king,!white);
    b[i]=moving;b[target]=captured;
    if(legal && s11_value(moving)<attacker_value) {
      attacker_value=s11_value(moving);from=i;
    }
  }
  if(from<0)return 0;
  if(s15_see_step_sink) ++*s15_see_step_sink;
  const auto moving=b[from],captured=b[target];
  const bool promoting=s11_piece_kind(moving)==1 &&
      target/8==(white?7:0);
  const auto placed=promoting?s11_promotion(white,'q'):moving;
  const int gain=s11_value(captured)+(promoting?s11_value(placed)-s11_value(moving):0);
  b[from]=PieceCode::empty;b[target]=placed;
  const int reply=s11_recapture(b,target,!white,remaining-1);
  b[from]=moving;b[target]=captured;
  return std::max(0,gain-reply);
}
int s11_see(const PositionSnapshot &snap,const OrderedMove &m) noexcept {
  std::array<PieceCode,64> b = empty_piece_squares();
  const auto squares=snap.squares();
  std::copy(squares.begin(),squares.end(),b.begin());
  const int from=static_cast<int>(m.text.from()),to=static_cast<int>(m.text.to());
  const auto moving=b[from];
  if(moving==PieceCode::empty)return -100000; // Defensive, never legal.
  const bool white=s11_white_piece(moving);
  const auto captured=m.legal_ep?(white?PieceCode::black_pawn:PieceCode::white_pawn):b[to];
  const bool promoting=m.text.size()==5;
  const auto placed=promoting?s11_promotion(white,m.text[4]):moving;
  const int gain=s11_value(captured)+(promoting?s11_value(placed)-s11_value(moving):0);
  if(m.legal_ep)b[to+(white?-8:8)]=PieceCode::empty;
  b[from]=PieceCode::empty;b[to]=placed;
  return gain-s11_recapture(b,to,!white,31);
}

// Optional scalar SEE/check/input differential verification.
bool s17c_verify() noexcept {
  static const bool on=[]() noexcept {
    const char *p=std::getenv("CELAB_S17C_VERIFY");
    return p && p[0]=='1' && p[1]=='\0';
  }();
  return on;
}
struct S17CBoard {
  std::array<PieceCode,64> b = empty_piece_squares();
  std::uint64_t sides[2]{}; // [0]=black, [1]=white, updated for each recapture
  int kings[2]{-1,-1};
  static unsigned color(bool white) noexcept {return white?1U:0U;}
  void initialize(std::span<const PieceCode> sq) noexcept {
    for(unsigned i=0;i<64;++i) {
      b[i]=sq[i];
      if(b[i]==PieceCode::empty)continue;
      const bool white=s11_white_piece(b[i]);
      sides[color(white)]|=std::uint64_t{1}<<i;
      if(s11_piece_kind(b[i])==6)kings[color(white)]=static_cast<int>(i);
    }
  }
  struct Undo {int from,to;PieceCode moving,captured;int oldKing,oldCapturedKing;};
  Undo push(int from,int to,PieceCode placed) noexcept {
    const auto moving=b[from], captured=b[to];
    const bool white=s11_white_piece(moving);
    const unsigned mine=color(white),theirs=color(!white);
    Undo u{from,to,moving,captured,kings[mine],kings[theirs]};
    sides[mine]&=~(std::uint64_t{1}<<from);
    sides[mine]|=std::uint64_t{1}<<to;
    if(captured!=PieceCode::empty && s11_white_piece(captured)!=white)
      sides[theirs]&=~(std::uint64_t{1}<<to);
    b[from]=PieceCode::empty;b[to]=placed;
    if(s11_piece_kind(moving)==6)kings[mine]=to;
    if(s11_piece_kind(captured)==6 && s11_white_piece(captured)!=white)kings[theirs]=-1;
    return u;
  }
  void pop(const Undo &u) noexcept {
    const bool white=s11_white_piece(u.moving);
    const unsigned mine=color(white),theirs=color(!white);
    b[u.from]=u.moving;b[u.to]=u.captured;
    sides[mine]|=std::uint64_t{1}<<u.from;
    sides[mine]&=~(std::uint64_t{1}<<u.to);
    if(u.captured!=PieceCode::empty && s11_white_piece(u.captured)!=white)
      sides[theirs]|=std::uint64_t{1}<<u.to;
    kings[mine]=u.oldKing;kings[theirs]=u.oldCapturedKing;
  }
  void remove(int square) noexcept {
    if(b[square]==PieceCode::empty)return;
    const bool white=s11_white_piece(b[square]);
    sides[color(white)]&=~(std::uint64_t{1}<<square);
    b[square]=PieceCode::empty;
  }
};
// S1.7d: target-centric native bitboards. The existing C3 board/king state
// remains the source of truth; piece-kind masks are updated for every push/pop.
// A square's eight rays are constant; only the nearest blocker can attack it.
// No vendored generator changes or dependencies on a particular CPU ISA.
constexpr std::uint64_t s17d_bit(int i) noexcept { return std::uint64_t{1}<<i; }
struct S17DRays {
  std::uint64_t rays[64][8]{}, knight[64]{}, king[64]{}, pawn[2][64]{};
  constexpr S17DRays() noexcept {
    constexpr int dx[8]={1,0,1,-1,-1,0,-1,1};
    constexpr int dy[8]={0,1,1,1,0,-1,-1,-1};
    // Directions 0..3 increase square index, 4..7 decrease it.
    for(int t=0;t<64;++t) {
      for(int d=0;d<8;++d)
        for(int x=t%8+dx[d],y=t/8+dy[d];x>=0&&x<8&&y>=0&&y<8;x+=dx[d],y+=dy[d])
          rays[t][d]|=s17d_bit(y*8+x);
      constexpr int nx[8]={1,2,2,1,-1,-2,-2,-1};
      constexpr int ny[8]={2,1,-1,-2,-2,-1,1,2};
      for(int d=0;d<8;++d) {
        const int x=t%8+nx[d],y=t/8+ny[d];
        if(x>=0&&x<8&&y>=0&&y<8)knight[t]|=s17d_bit(y*8+x);
        const int kx=t%8+dx[d],ky=t/8+dy[d];
        if(kx>=0&&kx<8&&ky>=0&&ky<8)king[t]|=s17d_bit(ky*8+kx);
      }
      for(int x=t%8-1;x<=t%8+1;x+=2)if(x>=0&&x<8) {
        if(t/8<7)pawn[0][t]|=s17d_bit(t+8-t%8+x);
        if(t/8>0)pawn[1][t]|=s17d_bit(t-8-t%8+x);
      }
    }
  }
};
constexpr S17DRays s17d_rays{};
struct S17DBoard : S17CBoard {
  std::uint64_t kinds[7]{}; // both colors, intersect with existing side masks
  void initialize(std::span<const PieceCode> sq) noexcept {
    for(int i=0;i<64;++i) {
      b[i]=sq[i];
      const int kind=s11_piece_kind(b[i]);
      if(!kind)continue;
      const unsigned side=color(s11_white_piece(b[i]));
      sides[side]|=s17d_bit(i);kinds[kind]|=s17d_bit(i);
      if(kind==6)kings[side]=i;
    }
  }
  Undo push(int from,int to,PieceCode placed) noexcept {
    const auto frombit=s17d_bit(from),tobit=s17d_bit(to);
    kinds[s11_piece_kind(b[from])]&=~frombit;
    if(b[to]!=PieceCode::empty)kinds[s11_piece_kind(b[to])]&=~tobit;
    kinds[s11_piece_kind(placed)]|=tobit;
    return S17CBoard::push(from,to,placed);
  }
  void pop(const Undo &u) noexcept {
    const auto frombit=s17d_bit(u.from),tobit=s17d_bit(u.to);
    kinds[s11_piece_kind(b[u.to])]&=~tobit;
    kinds[s11_piece_kind(u.moving)]|=frombit;
    if(u.captured!=PieceCode::empty)kinds[s11_piece_kind(u.captured)]|=tobit;
    S17CBoard::pop(u);
  }
  void remove(int square) noexcept {
    if(b[square]!=PieceCode::empty)kinds[s11_piece_kind(b[square])]&=~s17d_bit(square);
    S17CBoard::remove(square);
  }
};
template<class MaskState>
std::uint64_t s17d_attackers(const MaskState &state,int target,bool white) noexcept {
  const auto us=state.sides[S17CBoard::color(white)],occ=state.sides[0]|state.sides[1];
  const auto diag=us&(state.kinds[3]|state.kinds[5]);
  const auto straight=us&(state.kinds[4]|state.kinds[5]);
  std::uint64_t result=us&((s17d_rays.pawn[S17CBoard::color(white)][target]&state.kinds[1])|
      (s17d_rays.knight[target]&state.kinds[2])|(s17d_rays.king[target]&state.kinds[6]));
  for(int d=0;d<8;++d) {
    const auto sliders=(d%4>=2)?diag:straight;
    const auto ray=s17d_rays.rays[target][d];
    if(!(ray&sliders))continue;
    const auto blockers=ray&occ; // nonzero because sliders are occupied
    const int first=d<4?static_cast<int>(std::countr_zero(blockers)):
        63-static_cast<int>(std::countl_zero(blockers));
    result|=s17d_bit(first)&sliders;
  }
  return result;
}
struct S17EFullStages {
  const S17DBoard &s;
  std::uint64_t attackers;
  S17EFullStages(const S17DBoard &state,int t,bool white) noexcept:
    s(state),attackers(s17d_attackers(state,t,white)) {}
  template<int Kind> std::uint64_t get() const noexcept {
    /* E_STAGE */
    return attackers&s.kinds[Kind];
  }
};
template<unsigned Mode> int s17e_recapture(S17DBoard &,int,bool,int) noexcept;
// Static kind recursion is compiled away; no runtime sort or value comparisons.
template<unsigned Mode,int Kind=1,class Stages>
int s17e_choose(S17DBoard &s,Stages &g,int target,bool white,int remaining) noexcept {
  auto candidates=g.template get<Kind>();
  while(candidates) {
    const int from=int(std::countr_zero(candidates));candidates&=candidates-1;
    const auto moving=s.b[from],captured=s.b[target];
    const bool promoting=Kind==1 && target/8==(white?7:0);
    const auto placed=promoting?s11_promotion(white,'q'):moving;
    const int gain=s11_value(captured)+(promoting?s11_value(placed)-s11_value(moving):0);
    /* E_TRIAL */
    const auto undo=s.push(from,target,placed);
    const int king=s.kings[S17CBoard::color(white)];
    bool legal=false;
    if(king>=0) {
      /* E_SAFETY */
      legal=!s17d_attackers(s,king,!white);
    }
    if(legal) {
      /* E_SELECTED */
      const int reply=s17e_recapture<Mode>(s,target,!white,remaining-1);
      s.pop(undo);return std::max(0,gain-reply);
    }
    s.pop(undo);
  }
  if constexpr(Kind<6)return s17e_choose<Mode,Kind+1>(s,g,target,white,remaining);
  return 0;
}
template<unsigned Mode>
int s17e_recapture(S17DBoard &s,int target,bool white,int remaining) noexcept {
  /* E_RECAPTURE */
  if(remaining==0 || s11_piece_kind(s.b[target])==6)return 0;
  /* E_DISCOVERY */
  static_assert(Mode==5,"Only accepted E5 recapture is supported");
  S17EFullStages g(s,target,white);
  if(!g.attackers)return 0;
  return s17e_choose<Mode>(s,g,target,white,remaining);
}
template<unsigned Mode>
int s17e_optimized_see(const PositionSnapshot &snap,const OrderedMove &m) noexcept {
  S17DBoard s;s.initialize(snap.squares());
  const int from=int(m.text.from()),to=int(m.text.to());
  const auto moving=s.b[from];if(moving==PieceCode::empty)return -100000;
  const bool white=s11_white_piece(moving);
  const auto captured=m.legal_ep?(white?PieceCode::black_pawn:PieceCode::white_pawn):s.b[to];
  const bool promoting=m.text.size()==5;
  const auto placed=promoting?s11_promotion(white,m.text[4]):moving;
  const int gain=s11_value(captured)+(promoting?s11_value(placed)-s11_value(moving):0);
  if(m.legal_ep)s.remove(to+(white?-8:8));
  s.push(from,to,placed);
  return gain-s17e_recapture<Mode>(s,to,!white,31);
}


// S1.7f: a node-local scratchboard, constructed only after delta pruning
// has allowed the first SEE call. No child search shares this object.
bool s17f_same(const S17DBoard &a,const S17DBoard &b) noexcept {
  if(a.b!=b.b || a.sides[0]!=b.sides[0] || a.sides[1]!=b.sides[1] ||
     a.kings[0]!=b.kings[0] || a.kings[1]!=b.kings[1])return false;
  for(int i=0;i<7;++i)if(a.kinds[i]!=b.kinds[i])return false;
  return true;
}
int s17f_reused_see(S17DBoard &s,const OrderedMove &m) noexcept {
  const int from=int(m.text.from()),to=int(m.text.to());
  const auto moving=s.b[from];if(moving==PieceCode::empty)return -100000;
  const bool white=s11_white_piece(moving);
  const int ep_square=to+(white?-8:8);
  const auto captured=m.legal_ep?(white?PieceCode::black_pawn:PieceCode::white_pawn):s.b[to];
  const bool promoting=m.text.size()==5;
  const auto placed=promoting?s11_promotion(white,m.text[4]):moving;
  const int gain=s11_value(captured)+(promoting?s11_value(placed)-s11_value(moving):0);
  PieceCode ep_piece=PieceCode::empty;
  if(m.legal_ep){ep_piece=s.b[ep_square];s.remove(ep_square);}
  const auto undo=s.push(from,to,placed);
  const int result=gain-s17e_recapture<5>(s,to,!white,31);
  s.pop(undo);
  if(ep_piece!=PieceCode::empty){
    s.b[ep_square]=ep_piece;
    s.sides[S17CBoard::color(s11_white_piece(ep_piece))]|=s17d_bit(ep_square);
    s.kinds[s11_piece_kind(ep_piece)]|=s17d_bit(ep_square);
    if(s11_piece_kind(ep_piece)==6)s.kings[S17CBoard::color(s11_white_piece(ep_piece))]=ep_square;
  }
  return result;
}
// S1.7g.1: copy the existing snapshot's square array, not reconstruct masks.
bool s17g1_initialize(S17DBoard &state,const PositionSnapshot &snap,
                       const ChessCore &core,const Position &position) noexcept {
  detail::NativeSeeMasks masks;
  if(!detail::native_see_masks(core,position,masks))return false;
  const auto squares=snap.squares();
  std::copy(squares.begin(),squares.end(),state.b.begin());
  std::copy_n(masks.sides,2,state.sides);
  std::copy_n(masks.kinds,7,state.kinds);
  std::copy_n(masks.kings,2,state.kings);
  return true;
}
struct S17FNode {
  std::optional<S17DBoard> state;
  /* F_NODE_FIELDS */
  int see(const PositionSnapshot &snap,const OrderedMove &m,const ChessCore &core,const Position &position) noexcept {
    /* F_NODE_CALL */
    /* F_SCOPE */
    if(!state){
      /* F_INIT_START */
      state.emplace();
      const bool direct=s17g1_initialize(*state,snap,core,position);
      if(!direct)state->initialize(snap.squares());
      /* G1_COUNTS */
      if(s17c_verify()){
        S17DBoard expected;expected.initialize(snap.squares());
        if(!s17f_same(*state,expected)){
          std::fprintf(stderr,"CELAB_S17G1_INITIAL_STATE_MISMATCH\n");std::abort();
        }
      }
      /* F_INIT_END */
    }else { /* F_REUSE */ }
    const int result=s17f_reused_see(*state,m);
    if(s17c_verify()){
      S17DBoard fresh;fresh.initialize(snap.squares());
      const int e5=s17e_optimized_see<5>(snap,m),original=s11_see(snap,m);
      if(!s17f_same(*state,fresh)||result!=e5||result!=original){
        std::fprintf(stderr,"CELAB_S17F_SEE_OR_RESTORE_MISMATCH from=%u to=%u got=%d E5=%d S11=%d\n",unsigned(m.text.from()),unsigned(m.text.to()),result,e5,original);std::abort();
      }
    }
    return result;
  }
};


using detail::QPruningPolicy;
using detail::q_pruning_policy;
// ALL in-check evasions, promotions and EP captures remain unpruned.
// Material SEE and delta tests are heuristics, not exact positional bounds.
bool s12_prune_candidate(const QPruningPolicy &policy,unsigned /*qply*/,bool checked,
                         const OrderedMove &m,int see) noexcept {
  return policy.see_enabled && !checked && m.capture && m.text.size()!=5 && !m.legal_ep && see<=policy.see_cutoff_cp;
}
bool s16_delta_reject(const QPruningPolicy &policy,bool checked,bool capture,bool ep,
                      bool promotion,bool white,ChessEvalCentipawns static_score,
                      ChessEvalCentipawns bound,int captured_value) noexcept {
  const int margin=policy.delta_margin_cp;
  if(!policy.delta_enabled || checked || !capture || ep || promotion)return false;
  return white ? static_score+captured_value+margin<=bound :
                 static_score-captured_value-margin>=bound;
}

// Board-local postmove test: protect *every* capture that gives check,
// including discovered, slider, and knight checks. Never makes a real move.
bool s12_gives_check(const PositionSnapshot &snap,const OrderedMove &m) noexcept {
  std::array<PieceCode,64> b = empty_piece_squares();
  const auto squares=snap.squares();
  std::copy(squares.begin(),squares.end(),b.begin());
  const int from=static_cast<int>(m.text.from()),to=static_cast<int>(m.text.to());
  const auto moving=b[from];
  if(moving==PieceCode::empty)return true; // fail-open: do not prune
  const bool white=s11_white_piece(moving);
  if(m.legal_ep)b[to+(white?-8:8)]=PieceCode::empty;
  const auto placed=m.text.size()==5?s11_promotion(white,m.text[4]):moving;
  b[from]=PieceCode::empty;b[to]=placed;
  const int king=s11_king_square(b,!white);
  return king<0 || s11_attacked(b,king,white); // fail-open for bad snapshot
}

// S1.7h: root masks are immutable for the lifetime of the ranking loop.
// Only the hypothetical piece/occupancy masks are changed; no square copy,
// real make/undo, or vendor board escapes the private adapter.
bool s17h_mask_check(const detail::NativeSeeMasks &root,const PositionSnapshot &snap,
                     const OrderedMove &m) noexcept {
  const auto sq=snap.squares();
  const int from=int(m.text.from()),to=int(m.text.to());
  const auto moving=sq[from];
  if(moving==PieceCode::empty)return true;
  const bool white=s11_white_piece(moving);
  const unsigned side=S17CBoard::color(white),enemy=S17CBoard::color(!white);
  const int king=root.kings[enemy];
  if(king<0 || king==to || (m.legal_ep && king==to+(white?-8:8)))return true;
  auto masks=root;
  const auto erase=[&](int i) noexcept {
    const auto p=sq[i];if(p==PieceCode::empty)return;
    const auto bit=s17d_bit(i);
    masks.sides[S17CBoard::color(s11_white_piece(p))]&=~bit;
    masks.kinds[s11_piece_kind(p)]&=~bit;
  };
  if(m.legal_ep)erase(to+(white?-8:8));
  erase(from);erase(to);
  const auto placed=m.text.size()==5?s11_promotion(white,m.text[4]):moving;
  masks.sides[side]|=s17d_bit(to);
  masks.kinds[s11_piece_kind(placed)]|=s17d_bit(to);
  return s17d_attackers(masks,king,white)!=0;
}
// S1.10: direct native input on actual evaluation calls only.
ChessEvalPosition s110_eval_snapshot(const ChessCore &core,const Position &position,
                                    const PositionSnapshot &snap) {
  /* I_START */
  bool direct=false;
  auto value=detail::native_evaluation_snapshot(core,position,snap,direct,s17c_verify());
  /* I_END */
  return value;
}
struct S17HNode {
  // State 0: unqueried, 1: native masks ready, 2: unsupported adapter.
  unsigned status=0;
  detail::NativeSeeMasks root;
  bool check(const PositionSnapshot &snap,const OrderedMove &m,
             const ChessCore &core,const Position &position,unsigned reason) noexcept {
    (void)reason;
    bool result;
    if(status!=2){
      if(!status){status=detail::native_see_masks(core,position,root)?1U:2U; /* H_COPY */}
      else { /* H_REUSE */ }
    }
    if(status==1){
      /* H_NATIVE */
      result=s17h_mask_check(root,snap,m);
      if(s17c_verify() && result!=s12_gives_check(snap,m)){
        std::fprintf(stderr,"CELAB_S17H_CHECK_MISMATCH from=%u to=%u\n",unsigned(m.text.from()),unsigned(m.text.to()));std::abort();
      }
    }else{
      /* H_LEGACY */
      result=s12_gives_check(snap,m);
    }
    /* H_END */
    return result;
  }
};
// H2-C1.1 experimental: ONE capture and ONE promotion index, recorded during
// native move-fact preparation. Each compiled variant pays only for its policy.
struct H2C11Candidates {
  static constexpr std::uint16_t missing=UINT16_MAX;
  std::uint16_t first_promotion=missing;
  std::uint16_t chosen_capture=missing;
#if CELAB_H2C11_POLICY == 2 || CELAB_H2C11_POLICY == 3
  int best_capture_score=-100000;
#endif
};
#if CELAB_H2C11_POLICY == 2 || CELAB_H2C11_POLICY == 3
static int h2c11_piece_value(PieceCode p) noexcept {
  switch(p) {
    case PieceCode::white_pawn: case PieceCode::black_pawn: return 100;
    case PieceCode::white_knight: case PieceCode::black_knight: return 300;
    case PieceCode::white_bishop: case PieceCode::black_bishop: return 300;
    case PieceCode::white_rook: case PieceCode::black_rook: return 500;
    case PieceCode::white_queen: case PieceCode::black_queen: return 900;
    // Legal moves cannot capture kings, but handle unexpected facts safely.
    case PieceCode::white_king: case PieceCode::black_king: return 10000;
    case PieceCode::empty: return 0;
  }
  return 0;
}
#endif

void ordered_moves_into(std::vector<OrderedMove> &result, const ChessCore &c, const Position &p,
                        const CancellationToken *token,
                        const PositionSnapshot *snapshot) {
  result.clear();
  {
    auto legal = c.legal_moves(p);
    if (token && !legal.empty()) detail::tt_poll(*token);
    result.reserve(legal.size());
    for (auto &m : legal) {
      if (token) detail::tt_poll(*token);
      result.push_back({c.encode_move(p, *m), std::move(m)});
    }
  }
    // Legal en-passant captures are already members of this list.
  if (snapshot) {
    const auto squares = snapshot->squares();
    for (auto &m : result) {
      const unsigned from = unsigned(m.text[0] - 'a') + 8U * unsigned(m.text[1] - '1');
      const unsigned to = unsigned(m.text[2] - 'a') + 8U * unsigned(m.text[3] - '1');
      const auto piece = squares[from];
      m.pawn_move = piece == PieceCode::white_pawn || piece == PieceCode::black_pawn;
      m.legal_ep = m.pawn_move && m.text[0] != m.text[2] &&
          squares[to] == PieceCode::empty &&
          snapshot->en_passant_square() == std::optional<std::uint8_t>(static_cast<std::uint8_t>(to));
      m.capture = squares[to] != PieceCode::empty || m.legal_ep;
    }
  }
  std::sort(result.begin(), result.end(),
             [](const auto &a, const auto &b) { return a.text < b.text; });
  for (std::size_t i = 0; i < result.size(); ++i) {
    const auto &s = result[i].text;
    auto square = [&](int n) {
      return s[n] >= 'a' && s[n] <= 'h' && s[n + 1] >= '1' && s[n + 1] <= '8';
    };
    if ((s.size() != 4 && s.size() != 5) || !square(0) || !square(2) ||
        (s.size() == 5 &&
         (s[4] != 'b' && s[4] != 'n' && s[4] != 'q' && s[4] != 'r')) ||
        (i && result[i - 1].text == s))
      throw std::runtime_error("ambiguous/noncanonical legal move encoding");
  }
  // B4.1b retains the contiguous allocation for the next sibling.
}
std::vector<OrderedMove> ordered_moves(const ChessCore &c, const Position &p,
                                       const CancellationToken *token = nullptr,
                                       const PositionSnapshot *snapshot = nullptr) {
  std::vector<OrderedMove> result;
  ordered_moves_into(result,c,p,token,snapshot);
  return result;
}
// Keep the bounded scratch frame out of recursive traversal even under /Ob2.
// This helper changes only native batch construction; eager/reset sorts stay put.
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
void sort_native_batch_moves(std::vector<OrderedMove> &moves) {
  auto original_sort = [&] {
    std::sort(moves.begin(), moves.end(),
              [](const auto &a, const auto &b) { return a.text < b.text; });
  };
  const auto count = moves.size();
  if (count < 2) return;
  // An index occupies the low 16 bits. Do not truncate a larger list.
  if (count - 1 > std::numeric_limits<std::uint16_t>::max()) {
    original_sort();
    return;
  }
  for (const auto &move : moves)
    if ((move.text.size() != 4 && move.text.size() != 5) ||
        (move.text.size() == 5 && move.text[4] == '\0')) {
      original_sort();
      return; // The unchanged validation below rejects malformed text.
    }
  std::array<std::uint64_t, 128> local;
  std::vector<std::uint64_t> dynamic;
  if (count > local.size()) dynamic.resize(count); // Fallible, before record mutation.
  auto *entries = count <= local.size() ? local.data() : dynamic.data();
  for (std::size_t i = 0; i < count; ++i) {
    const auto &s = moves[i].text;
    std::uint64_t key = 0;
    for (std::size_t j = 0; j < 5; ++j)
      key = (key << 8) | (j < s.size() ? static_cast<unsigned char>(s[j]) : 0U);
    entries[i] = (key << 16) | static_cast<std::uint16_t>(i);
  }
  std::sort(entries, entries + count);
  // All fallible preparation is complete. Whole-record cycles retain owners,
  // facts, claims and original certificate ordinals. No polls or board mutation.
  static_assert(std::is_nothrow_move_constructible_v<OrderedMove>);
  static_assert(std::is_nothrow_move_assignable_v<OrderedMove>);
  constexpr std::uint64_t visited = std::uint64_t{1} << 63;
  auto permute = [&]() noexcept {
    for (std::size_t start = 0; start < count; ++start) {
      if (entries[start] & visited) continue;
      auto source = static_cast<std::uint16_t>(entries[start]);
      entries[start] |= visited;
      if (source == start) continue;
      OrderedMove saved = std::move(moves[start]);
      auto dest = start;
      while (source != start) {
        moves[dest] = std::move(moves[source]);
        dest = source;
        source = static_cast<std::uint16_t>(entries[dest]);
        entries[dest] |= visited;
      }
      moves[dest] = std::move(saved);
    }
  };
  permute();
}
// Shared with the implementation-including regression translation unit only.
void validate_native_batch_moves(const std::vector<OrderedMove> &result) {
  for (std::size_t i = 0; i < result.size(); ++i) {
    const auto &s = result[i].text;
    auto square = [&](int n) {
      return s[n] >= 'a' && s[n] <= 'h' && s[n + 1] >= '1' && s[n + 1] <= '8';
    };
    if ((s.size() != 4 && s.size() != 5) || !square(0) || !square(2) ||
        (s.size() == 5 && (s[4] != 'b' && s[4] != 'n' && s[4] != 'q' && s[4] != 'r')) ||
        (i && result[i - 1].text == s))
      throw std::runtime_error("ambiguous/noncanonical legal move encoding");
  }
}
// The generic eager path above stays the reference/fallback. Native horizon leaves
// keep the same text/fact/validation rules without allocating unused Mv owners.
void batch_ordered_moves_into(
    std::vector<OrderedMove> &result, const ChessCore &c, const Position &p,
    const detail::NativeMoveBatch &batch,
    const CancellationToken *token, const PositionSnapshot &snapshot,
    H2C11Candidates *h2c11 = nullptr) {
  result.clear();
  const auto count = detail::native_move_batch_size(batch);
  if (token && count) detail::tt_poll(*token);
  result.reserve(count);
  H2C11Candidates candidates = h2c11 ? *h2c11 : H2C11Candidates{};
  if (count) {
    if (token) detail::tt_poll(*token);
    const detail::NativeBatchEncoder encoder(c, p, batch);
    const auto squares=snapshot.squares();
    for (std::size_t i=0; i<count; ++i) {
      if (i && token) detail::tt_poll(*token);
      // Identity only: no UCI encoding, sorting-key creation, or record permutation.
      OrderedMove m{detail::SearchMoveIdentity::from_native(encoder.identity(i)), {}};
      m.native_ordinal = static_cast<std::uint16_t>(i);
      const auto id=m.text.native_move();
      const unsigned from=id.from(), to=id.uci_to();
      const auto piece=squares[from];
      m.pawn_move=piece==PieceCode::white_pawn || piece==PieceCode::black_pawn;
      m.legal_ep=m.pawn_move && (from%8 != to%8) &&
          squares[to]==PieceCode::empty &&
          snapshot.en_passant_square()==std::optional<std::uint8_t>(static_cast<std::uint8_t>(to));
      m.capture=squares[to]!=PieceCode::empty || m.legal_ep;
      // Record H2 preference in the same pass as move construction.
      if (h2c11) {
        if (i >= H2C11Candidates::missing)
          throw std::logic_error("H2-C1.1 native list exceeds index capacity");
        const auto index=static_cast<std::uint16_t>(i);
        if (m.text.native_move().kind()==detail::NativeBinaryMove::promotion &&
            candidates.first_promotion==H2C11Candidates::missing)
          candidates.first_promotion=index;
        if (m.capture) {
#if CELAB_H2C11_POLICY == 1
          // First capture: no material scoring and no second list pass.
          if (candidates.chosen_capture==H2C11Candidates::missing)
            candidates.chosen_capture=index;
#elif CELAB_H2C11_POLICY == 2 || CELAB_H2C11_POLICY == 3
          const auto victim=m.legal_ep ? PieceCode::white_pawn : squares[to];
          const int captured=h2c11_piece_value(victim);
#if CELAB_H2C11_POLICY == 2
          const int priority=captured; // Most valuable victim.
#else
          const int priority=captured-h2c11_piece_value(piece); // Victim - attacker.
#endif
          if (priority>candidates.best_capture_score) {
            candidates.best_capture_score=priority;
            candidates.chosen_capture=index;
          }
#else
#error "Unsupported H2-C1.1 policy"
#endif
        }
      }
      result.push_back(std::move(m));
    }
  }
  if (h2c11) *h2c11 = candidates;
  // Native generator output is canonical by original ordinal. The vendored
  // library's legal generator already certifies uniqueness; no UCI text exists.
}
std::vector<OrderedMove> batch_ordered_moves(
    const ChessCore &c, const Position &p, const detail::NativeMoveBatch &batch,
    const CancellationToken *token, const PositionSnapshot &snapshot) {
  std::vector<OrderedMove> result;
  batch_ordered_moves_into(result,c,p,batch,token,snapshot);
  return result;
}
// Explicit restoration propagates undo failures as traversal errors, even when
// unwinding an evaluator failure. Never throw from a cleanup destructor.
template <class F>
auto with_move(const ChessCore &c, Position &p, const Move &m, F f) {
  if (native_chess_core(c)) {
    detail::NativeUndoFrame token; // Stack-owned; no per-edge Undo allocation.
    detail::make_native_search_move(c, p, m, token);
    using T = decltype(f());
    std::optional<T> result;
    try {
      result.emplace(f());
    } catch (...) {
      detail::undo_native_search_move(c, p, token);
      throw;
    }
    detail::undo_native_search_move(c, p, token);
    return std::move(*result);
  }
  auto token = c.make_move(p, m);
  using T = decltype(f());
  std::optional<T> result;
  try {
    result.emplace(f());
  } catch (...) {
    c.undo_move(p, *token);
    throw;
  }
  c.undo_move(p, *token);
  return std::move(*result);
}
// B2 experiment: native inner batches need no heap-owned executable move.
// The adapter checks the same owner/frame/ordinal certificate as materialization.
template <class F>
auto with_native_batch_move(const ChessCore &c, Position &p,
                            const detail::NativeMoveBatch &batch,
                            std::size_t ordinal, F f) {
  detail::NativeUndoFrame frame;
  detail::make_native_search_batch_move(c, p, batch, ordinal, frame);
  using T = decltype(f());
  std::optional<T> result;
  try {
    result.emplace(f());
  } catch (...) {
    detail::undo_native_search_move(c, p, frame);
    throw;
  }
  detail::undo_native_search_move(c, p, frame);
  return std::move(*result);
}

bool same_snapshot(const ChessEvalPosition &a, const ChessEvalPosition &b) {
  // Compare fields, never padding bytes.
  return std::equal(std::begin(a.bitboards), std::end(a.bitboards),
                    std::begin(b.bitboards)) &&
         a.side_to_move == b.side_to_move &&
         a.castling_rights == b.castling_rights &&
         a.en_passant_square == b.en_passant_square &&
         a.halfmove_clock == b.halfmove_clock &&
         a.fullmove_number == b.fullmove_number;
}
} // namespace
RepetitionSignature repetition_signature(const ChessCore &c,
                                         const Position &p) {
  auto s = c.snapshot(p);
  RepetitionSignature r;
  std::copy(s->squares().begin(), s->squares().end(), r.pieces.begin());
  r.side = s->side_to_move();
  r.castling = {s->can_castle_kingside(Side::white),
                s->can_castle_queenside(Side::white),
                s->can_castle_kingside(Side::black),
                s->can_castle_queenside(Side::black)};
  if (auto ep = s->en_passant_square()) {
    for (const auto &m : ordered_moves(c, p)) {
      auto from = unsigned(m.text[0] - 'a') + 8U * unsigned(m.text[1] - '1');
      auto to = unsigned(m.text[2] - 'a') + 8U * unsigned(m.text[3] - '1');
      auto piece = r.pieces[from];
      if (to == *ep && m.text[0] != m.text[2] &&
          r.pieces[to] == PieceCode::empty &&
          (piece == PieceCode::white_pawn || piece == PieceCode::black_pawn)) {
        r.legal_ep = ep;
        break;
      }
    }
  }
  return r;
}
GameHistory GameHistory::starting_at(const ChessCore &c, const Position &p,
                                     bool complete) {
  GameHistory h;
  h.occurrences_.push_back(repetition_signature(c, p));
  h.last_ = evaluation_snapshot(*c.snapshot(p));
  h.complete_ = complete;
  return h;
}
bool GameHistory::matches_root(const ChessCore &c, const Position &p) const {
  return !occurrences_.empty() &&
         same_snapshot(last_, evaluation_snapshot(*c.snapshot(p))) &&
         occurrences_.back() == repetition_signature(c, p);
}
GameHistory GameHistory::after_move(const ChessCore &c, const Position &current,
                                    std::string_view text) const {
  if (!matches_root(c, current))
    throw std::invalid_argument("history does not end at current position");
  auto p = c.clone(current);
  auto m = c.decode_move(*p, text);
  auto token = c.make_move(*p, *m);
  auto h = *this;
  h.occurrences_.push_back(repetition_signature(c, *p));
  h.last_ = evaluation_snapshot(*c.snapshot(*p));
  return h;
}
GameHistory GameHistory::replay(const ChessCore &c, const Position &start,
                                const std::vector<std::string> &moves,
                                bool complete) {
  auto p = c.clone(start);
  auto h = starting_at(c, *p, complete);
  for (const auto &text : moves) {
    h = h.after_move(c, *p, text);
    auto m = c.decode_move(*p, text);
    auto token = c.make_move(*p, *m);
  }
  return h;
}
namespace {
// A prepared node owns one legal list and its position-specific facts.
enum class PreparationMode { eager, native_claim_free_leaf, native_horizon_batch, native_inner_batch, native_inner_deferred };
enum class PreparationPurpose { eager, search_horizon, search_inner };
struct PreparedNode {
  std::uint64_t audit_prepare_ns=0;
  std::unique_ptr<const PositionSnapshot> snapshot;
  std::vector<OrderedMove> legal;
  // Exact count for deferred inner batches; 0/1 availability for claim-free leaves.
  std::size_t native_legal_count = 0;
  PreparationMode mode = PreparationMode::eager;
  RepetitionSignature repetition;
  detail::NativeSearchMetadata native_meta{};
  bool claims_ready = false;
  bool claim_now_threefold = false;
  bool claim_now_fifty = false;
  // IE1: use an out-of-domain sentinel, no separate validity flag.
  ChessEvalCentipawns ie_score = INT32_MIN;
  detail::NativeMoveBatchOwner batch;
  H2C11Candidates h2c11{};
  std::size_t legal_count() const {
    return (mode == PreparationMode::native_claim_free_leaf ||
            mode == PreparationMode::native_inner_deferred) ? native_legal_count : legal.size();
  }
};
// Stack-only compatibility adapter for existing snapshot consumers. It is
// created after the node reaches its destination, never stored in the node,
// never points to the live board, and is never returned outside traversal.
class PreparedView final : public PositionSnapshot {
    const PreparedNode& n;
public:
    explicit PreparedView(const PreparedNode& node) noexcept : n(node) {}
    std::span<const PieceCode,64> squares() const noexcept override {
        return n.snapshot ? n.snapshot->squares() : std::span<const PieceCode,64>(n.repetition.pieces);
    }
    Side side_to_move() const noexcept override {
        return n.snapshot ? n.snapshot->side_to_move() : n.repetition.side;
    }
    bool can_castle_kingside(Side s) const noexcept override {
        return n.snapshot ? n.snapshot->can_castle_kingside(s) : n.repetition.castling[s==Side::white?0:2];
    }
    bool can_castle_queenside(Side s) const noexcept override {
        return n.snapshot ? n.snapshot->can_castle_queenside(s) : n.repetition.castling[s==Side::white?1:3];
    }
    std::optional<std::uint8_t> en_passant_square() const noexcept override {
        return n.snapshot ? n.snapshot->en_passant_square() : n.native_meta.raw_ep;
    }
    std::uint32_t halfmove_clock() const noexcept override {
        return n.snapshot ? n.snapshot->halfmove_clock() : n.native_meta.half;
    }
    std::uint32_t fullmove_number() const noexcept override {
        return n.snapshot ? n.snapshot->fullmove_number() : n.native_meta.full;
    }
    std::uint32_t schema_version() const noexcept override {
        return n.snapshot ? n.snapshot->schema_version() : position_snapshot_schema_version;
    }
};
// Automatic eager incremental evaluation for host-recognized providers.
// Unsupported providers and generic adapters retain the normal ABI path.
// Layout-only mirror of the frozen PreparedNode; never instantiated.
struct IEOriginalNodeLayout {
  std::uint64_t audit_prepare_ns;
  std::unique_ptr<const PositionSnapshot> snapshot;
  std::vector<OrderedMove> legal;
  std::size_t native_legal_count;
  PreparationMode mode;
  RepetitionSignature repetition;
  detail::NativeSearchMetadata native_meta;
  bool claims_ready,claim_now_threefold,claim_now_fifty;
  detail::NativeMoveBatchOwner batch;
  H2C11Candidates h2c11;
};
static_assert(sizeof(ChessEvalCentipawns)==4);
static_assert(sizeof(PreparedNode)<=sizeof(IEOriginalNodeLayout)+8);
struct IEPolicy {
  unsigned mode=0; // 0 snapshot fallback, 1 material eager, 5 C1 eager, 6 L-PST
  std::array<int,5> weights{};
#if CHESS_LAB_IE_DIAGNOSTICS
  bool trace=false,verify=false;
#endif
};
IEPolicy ie_policy(const ChessCore &core,const Evaluator &e) {
  IEPolicy p;
  if(!native_chess_core(core))return p;
  const auto kind=detail::incremental_evaluator_kind(e);
  const auto &id=e.identity();
  if(id.abi_major!=2 || id.abi_minor!=0 || id.snapshot_major!=1 || id.snapshot_minor!=0)return p;
  if(kind==6 && id.module_id=="org.chesslab.experimental.r8strength.h53-n05-q10-k20" &&
      id.module_version=="1.0.0" && id.canonical_configuration=="{}") {
    p.mode=6;
  } else if(kind==5 && id.module_id=="org.chesslab.experimental.e1.materialpst" &&
     id.module_version=="1.0.0" && id.canonical_configuration=="{}") {
    p.mode=5;
  } else if(kind==1 && id.module_id=="org.chesslab.material" && id.module_version=="2.0.0") {
    std::string_view text=id.canonical_configuration;
    auto take=[&](std::string_view prefix,int index) {
      if(!text.starts_with(prefix))return false;
      text.remove_prefix(prefix.size());
      int value=-1;
      auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);
      if(parsed.ec!=std::errc{} || value<0 || value>16000)return false;
      text.remove_prefix(static_cast<std::size_t>(parsed.ptr-text.data()));
      p.weights[index]=value;
      return true;
    };
    if(!take("{\"bishop_cp\":",2) || !take(",\"knight_cp\":",1) ||
       !take(",\"pawn_cp\":",0) || !take(",\"queen_cp\":",4) ||
       !take(",\"rook_cp\":",3) || text!="}")return {};
    p.mode=1;
  }
#if CHESS_LAB_IE_DIAGNOSTICS
  p.trace=p.mode && std::getenv("CELAB_IE_TRACE")!=nullptr;
  p.verify=p.mode && std::getenv("CELAB_IE_VERIFY")!=nullptr;
#endif
  return p;
}
bool ie_zero_delta(const OrderedMove &m) noexcept {
  const auto kind=m.text.native_move().kind();
  return kind==detail::NativeBinaryMove::castling ||
    (!m.capture && kind!=detail::NativeBinaryMove::promotion &&
     kind!=detail::NativeBinaryMove::en_passant);
}
ChessEvalCentipawns ie_delta(const IEPolicy &p,const PreparedNode &parent,
                            const OrderedMove &m) {
  const auto id=m.text.native_move();
  const PreparedView view(parent);
  int gain=0;
  if (id.kind()==detail::NativeBinaryMove::en_passant) gain=p.weights[0];
  else if(m.capture) {
    const unsigned victim=static_cast<unsigned>(view.squares()[id.raw_to()]);
    if(victim>=12 || victim%6>=5) throw std::logic_error("IE1 invalid capture victim");
    gain=p.weights[victim%6];
  }
  if (id.kind()==detail::NativeBinaryMove::promotion)
    gain+=p.weights[id.promotion_index()+1]-p.weights[0];
  return view.side_to_move()==Side::white?gain:-gain;
}
RepetitionSignature snapshot_repetition(const PositionSnapshot &s) {
  RepetitionSignature r;
  std::copy(s.squares().begin(), s.squares().end(), r.pieces.begin());
  r.side = s.side_to_move();
  r.castling = {s.can_castle_kingside(Side::white),
                s.can_castle_queenside(Side::white),
                s.can_castle_kingside(Side::black),
                s.can_castle_queenside(Side::black)};
  return r;
}
bool history_contains(std::span<const RepetitionSignature> history,
                      const RepetitionSignature &child,
                      const CancellationToken *token) {
  if (token) detail::tt_poll(*token);
  for (const auto &entry : history) {
    if (token) detail::tt_poll(*token);
    if (entry == child) return true;
  }
  return false;
}
// S1.11a: retain a native snapshot allocation per child recursion slot.
using S111SnapshotOwner=std::unique_ptr<const PositionSnapshot>;
S111SnapshotOwner s111_snapshot(const ChessCore &c,const Position &p,
                                S111SnapshotOwner *spare) {
  /* J_START */
  const bool reused=spare && detail::native_refresh_search_snapshot(c,p,*spare);
  auto result=reused?std::move(*spare):c.snapshot(p);
  /* J_END */
  if(reused && s17c_verify()) {
    const auto ref=c.snapshot(p);
    const auto &a=*result;const auto &b=*ref;
    bool same=std::equal(a.squares().begin(),a.squares().end(),b.squares().begin()) &&
       a.side_to_move()==b.side_to_move() && a.en_passant_square()==b.en_passant_square() &&
       a.halfmove_clock()==b.halfmove_clock() && a.fullmove_number()==b.fullmove_number() &&
       a.schema_version()==b.schema_version();
    for(auto side:{Side::white,Side::black})same=same &&
      a.can_castle_kingside(side)==b.can_castle_kingside(side) &&
      a.can_castle_queenside(side)==b.can_castle_queenside(side);
    if(!same)throw std::logic_error("S1.11a recycled snapshot mismatch");
  }
  return result;
}
// Only recursive native frames in the accepted mode use direct identity.
// Root, generic, and other experimental modes retain detached snapshots.
void s112_prepare_identity(PreparedNode& node,const ChessCore& c,const Position& p,
                           S111SnapshotOwner* spare) {
    if (spare && native_chess_core(c)) {
        /* S112_START */
        detail::native_read_search_identity(c,p,node.repetition.pieces,
            node.repetition.side,node.repetition.castling,node.native_meta);
        /* S112_END */
    } else {
        node.snapshot=s111_snapshot(c,p,spare);
    }
}
PreparedNode prepare_node(const ChessCore &c, const Position &p,
                          const CancellationToken *token = nullptr,
                          std::optional<std::span<const RepetitionSignature>> leaf_history = {},
                          bool tt_search_horizon = false,
                          bool parent_has_duplicate = false,
                          bool native_search_inner = false,
                          std::vector<OrderedMove> *recycled = nullptr,
                          S111SnapshotOwner *snapshot_spare = nullptr) {
  PreparedNode node;
  if (recycled) {
    assert(recycled->empty());
    node.legal.swap(*recycled); // Take capacity, no copy or allocation.
  }
  try {
  s112_prepare_identity(node,c,p,snapshot_spare);
  if (leaf_history && native_chess_core(c) &&
      !PreparedView(node).en_passant_square() && PreparedView(node).halfmove_clock() < 99) {
    if(node.snapshot) node.repetition = snapshot_repetition(*node.snapshot);
    if (token) detail::tt_poll(*token);
    if (!parent_has_duplicate && !history_contains(*leaf_history, node.repetition, token)) {
      // C4.2: certified claim-free horizon needs existence, not an exact
      // count. Pinned native library's ONE_MOVE_ONLY generator returns after
      // finding its first legal move. 0/1 is a presence sentinel used only
      // for terminal classification, never for deferred batch expansion.
      if (token) detail::tt_poll(*token);
      node.native_legal_count = native_has_any_legal_move(c, p) ? 1U : 0U;
      if (token) detail::tt_poll(*token); // Including zero-move terminals.
      // Poll once after positive availability; the faster ONE_MOVE_ONLY
      // generation does not provide per-member callbacks. The original
      // full-list path remains responsible for per-member polling elsewhere.
      if (node.native_legal_count && token) detail::tt_poll(*token);
      node.mode = PreparationMode::native_claim_free_leaf;
      return node;
    }
  }
  const bool native_search_horizon = tt_search_horizon || leaf_history.has_value();
  if (native_chess_core(c)) { // Include iterative root in native generator order.
    if (token) detail::tt_poll(*token);
    node.batch = detail::prepare_native_move_batch(c, p);
    if (token) detail::tt_poll(*token); // Including zero-legal terminal positions.
    batch_ordered_moves_into(node.legal, c, p, *node.batch, token, PreparedView(node), &node.h2c11);
    node.mode = native_search_horizon ? PreparationMode::native_horizon_batch
                                  : PreparationMode::native_inner_batch;
  } else {
    ordered_moves_into(node.legal, c, p, token, node.snapshot.get());
  }
  if(node.snapshot) node.repetition = snapshot_repetition(*node.snapshot);
  auto &r = node.repetition;
  if (auto ep = PreparedView(node).en_passant_square())
    for (const auto &move : node.legal)
      if (move.legal_ep) { r.legal_ep = ep; break; }
  return node;
  } catch (...) {
    // A failed prepare must not lose the retained capacity. No board
    // state, TT state, or cancellation boundary is modified here.
    if (recycled) { node.legal.clear(); recycled->swap(node.legal); }
    throw;
  }
}
// Prepare a native positive-depth node without encoding, sorting, or
// materializing its moves. The complete native legal batch is retained so
// there is no second native move-generation pass after a TT miss.
PreparedNode prepare_deferred_inner(const ChessCore &c, const Position &p,
                                   const CancellationToken *token,
                                   std::vector<OrderedMove> *recycled,
                                   S111SnapshotOwner *snapshot_spare = nullptr) {
  PreparedNode node;
  if (recycled) {
    assert(recycled->empty());
    node.legal.swap(*recycled);
  }
  try {
    s112_prepare_identity(node,c,p,snapshot_spare);
    if (token) detail::tt_poll(*token);
    node.batch = detail::prepare_native_move_batch(c, p);
    if (token) detail::tt_poll(*token);
    node.native_legal_count = detail::native_move_batch_size(*node.batch);
    if(node.snapshot) node.repetition = snapshot_repetition(*node.snapshot);
    if (auto ep = PreparedView(node).en_passant_square(); ep &&
        detail::native_has_legal_en_passant(c, p))
      node.repetition.legal_ep = ep;
    node.mode = PreparationMode::native_inner_deferred;
    ++t13a_counts.lazy_prepared;
    return node;
  } catch (...) {
    if (recycled) { node.legal.clear(); recycled->swap(node.legal); }
    throw;
  }
}
void expand_deferred_inner(PreparedNode &node, const ChessCore &c,
                           const Position &p, const CancellationToken *token) {
  assert(node.mode == PreparationMode::native_inner_deferred && node.batch);
  try {
    batch_ordered_moves_into(node.legal,c,p,*node.batch,token,PreparedView(node),&node.h2c11);
    if (node.legal.size() != node.native_legal_count)
      throw std::logic_error("T1.3a deferred native batch count drift");
    // The native legality helper must agree with the original batch-derived
    // repetition signature, including rare legal en-passant transitions.
    auto expected=snapshot_repetition(PreparedView(node));
    if (auto ep=PreparedView(node).en_passant_square())
      for (const auto &m:node.legal)
        if (m.legal_ep) { expected.legal_ep=ep; break; }
    if (!(expected == node.repetition))
      throw std::logic_error("T1.3a deferred repetition mismatch");
    node.mode=PreparationMode::native_inner_batch;
    ++t13a_counts.lazy_expanded;
  } catch (...) {
    detail::invalidate_native_move_batch(*node.batch);
    throw;
  }
}
// All recursive values AND bounds use root-relative mate distances: a terminal
// at ply P is Mate(P). This is the order-preserving coordinate transform of
// node-relative Mate(0), avoiding lossy inverse bound transforms at Mate(0).
struct Line {
  SearchScore score;
  detail::PrivateDecision action;
  detail::PackedPV pv;
  PVEnd end;
  std::string intended;
};
bool canonical_before(const detail::PrivateDecision &a, const detail::PrivateDecision &b) {
  auto rank=[](DecisionKind k){return k==DecisionKind::claim_draw ? 0
         : k==DecisionKind::claim_draw_with_intended_move ? 1 : 2;};
  return rank(a.kind)!=rank(b.kind) ? rank(a.kind)<rank(b.kind) : a.move<b.move;
}
bool canonical_before(const ChessDecision &a, const ChessDecision &b) {
  auto rank = [](DecisionKind k) {
    return k == DecisionKind::claim_draw ? 0
         : k == DecisionKind::claim_draw_with_intended_move ? 1 : 2;
  };
  return rank(a.kind) != rank(b.kind) ? rank(a.kind) < rank(b.kind)
                                     : a.move < b.move;
}
struct ReclaimPreparedMoves {
  std::optional<PreparedNode> &prepared;
  std::vector<OrderedMove> &spare;
  S111SnapshotOwner *snapshot_spare=nullptr;
  ~ReclaimPreparedMoves() noexcept {
    if (!prepared) return;
    prepared->legal.clear(); // Destroy owners before reusing capacity.
    spare.swap(prepared->legal);
    if(snapshot_spare) *snapshot_spare=std::move(prepared->snapshot);
  }
};
struct Traversal {
  const ChessCore &core;
  Position &position;
  Evaluator &evaluator;
  SearchOptions options;
  SearchStatistics &stats;
  std::vector<RepetitionSignature> history;
  const QPruningPolicy q_policy=q_pruning_policy(evaluator.identity());
#if defined(CELAB_H2_POLICY) && CELAB_H2_POLICY >= 1 && CELAB_H2_POLICY <= 4
  // Place experimental fields after the six positional aggregate-initialized
  // Traversal members. Every new field is self-initialized.
  std::array<detail::SearchMoveIdentity,65> h2_killer{};
  std::array<bool,65> h2_killer_valid{};
  static bool h2_promotion(const OrderedMove &m) noexcept {
    return m.text.native() ? m.text.native_move().kind()==detail::NativeBinaryMove::promotion
                           : m.text.size()==5;
  }
#endif

  std::uint64_t s11_qnodes=0,s11_see_calls=0,s11_see_ns=0,
      s11_standpat_cutoffs=0,s11_search_cutoffs=0,s11_sorted_nodes=0,
      s11_searched=0,s11_captures=0,s11_promotions=0,s11_ep=0,
      s11_evasions=0,s11_emergency=0,s11_see_negative=0,
      s11_see_zero=0,s11_see_positive=0;
  std::array<std::uint64_t,65> s11_qhist{};
  std::uint64_t s12_candidates=0,s12_pruned=0,s12_check_protected=0;
  std::uint64_t s15_zero_pruned=0,s15_check_pruned=0,
    s15_ep_pruned=0,s15_see_recaptures=0;
  std::uint64_t s16_delta_tested=0,s16_delta_pruned=0,
    s16_delta_check_protected=0,s16_positive_pruned=0,
    s16_top_pruned=0,s16_positive_check_protected=0;
  std::uint64_t s17a_stage5=0,s17a_lazy_expansions=0,
    s17a_claim_fallbacks=0,s17a_generated=0,
    s17a_quiet_promo_generated=0,s17a_capture_promo_generated=0,
    s17a_quiet_promo_eligible=0,s17a_capture_promo_eligible=0,
    s17a_quiet_promo_searched=0,s17a_capture_promo_searched=0,
    s17a_excluded_quiet_promo=0;
  CancellationToken cancellation{};
  const CompletedDepth *previous = nullptr;
  std::vector<detail::SearchMoveIdentity> path{};
  detail::TTSession *cache = nullptr;
  // Each recursive ply owns exactly one currently active prepared list.
  // Retain capacity by ply between siblings; no globally shared storage.
  std::size_t root_history_size = history.size();
  std::array<std::vector<OrderedMove>,65> recycled_moves{};
  std::array<S111SnapshotOwner,65> recycled_snapshots{};
  bool has_duplicate = detail::initial_history_has_duplicates(history);
  detail::OrderingTree *ordering = nullptr;
  detail::OrderingTree::Index ordering_node = 0;
  int ordering_ply = 0;
#if defined(CHESS_LAB_ORDERING_B2)
  bool ordering_maintenance = false;
#endif
  // An invalid B2 index cannot acquire a child record. Keep explicit timing
  // scopes on the original path and retain apply() miss accounting.
  bool ordering_records() const noexcept {
#if defined(CHESS_LAB_ORDERING_B2)
    return ordering && (ordering_node != detail::OrderingTree::invalid || ordering_maintenance);
#else
    return ordering != nullptr;
#endif
  }
  bool s31_enabled = false;
  bool s32_dynamic = false;
  std::unique_ptr<S41History> s41{};
  bool s41_trace=false;
  struct S41Counts {std::uint64_t nodes=0, eligible=0, scans=0, examined=0, positive=0, rotated=0, rewards=0, cutoffs=0, first_cutoffs=0, picked_first_cutoffs=0, penalty_attempts=0, penalty_changes=0;} s41_counts{};
  std::array<std::uint64_t,4> s32_attempted{}, s32_researched{};
  std::uint64_t s31_attempted=0, s31_researched=0, s31_accepted=0,
      s31_check_protected=0, s31_max_ply=0;
  const IEPolicy ie=ie_policy(core,evaluator);
#ifdef CELAB_IE4_CERTIFIED_SHA
  detail::IE4Session ie4{evaluator,bool(native_chess_core(core)),history.back().pieces};
#endif
  // The const IE policy fixes the active member for this traversal's lifetime.
  // No type tag or per-access dispatch: the existing mode checks guard all uses.
  using IE2Frames=std::array<detail::ie2::State,66>;
  using LPSTFrames=std::array<detail::lpst::State,66>;
  union IEFrames {
    unsigned char inactive;
    IE2Frames c1;
    LPSTFrames lpst;
    explicit IEFrames(unsigned mode) noexcept : inactive{} {
      if(mode==5) std::construct_at(std::addressof(c1));
      else if(mode==6) std::construct_at(std::addressof(lpst));
    }
  };
  static_assert(std::is_trivially_destructible_v<IE2Frames> && std::is_trivially_destructible_v<LPSTFrames>);
  static_assert(sizeof(IEFrames)==sizeof(LPSTFrames));
  IEFrames ie_frames{ie.mode};
#if CHESS_LAB_IE_DIAGNOSTICS
  std::uint64_t ie_requests=0,ie_full=0,ie_delta_updates=0,ie_copies=0,
    ie_children=0,ie_quiet=0,ie_capture=0,ie_promotion=0,ie_seed=0,
    ie_verified=0,ie_cache_reads=0,ie_qrequests=0,ie_ep=0,ie_castle=0;
  ~Traversal() {
    if(ie.trace) std::fprintf(stderr,"CELAB_IE_STORAGE shared_bytes=%zu traversal_bytes=%zu mode=%u\n",sizeof(IEFrames),sizeof(Traversal),ie.mode);
    if(ie.trace && ie.mode==6) std::fprintf(stderr,"CELAB_LPST state_bytes=%zu frame_bytes=%zu traversal_bytes=%zu\n",sizeof(detail::lpst::State),sizeof(LPSTFrames),sizeof(Traversal));
    if(ie.trace && ie.mode==5) std::fprintf(stderr,"CELAB_IE2 state_bytes=%zu frame_bytes=%zu traversal_bytes=%zu\n",sizeof(detail::ie2::State),sizeof(IE2Frames),sizeof(Traversal));
    if(ie.trace)std::fprintf(stderr,
      "CELAB_IE mode=%u requests=%llu full=%llu delta=%llu copies=%llu children=%llu quiet=%llu capture=%llu promotion=%llu seed=%llu verified=%llu cached=%llu qrequests=%llu ep=%llu castle=%llu original_node_bytes=%zu node_bytes=%zu move_bytes=%zu\n",
      ie.mode,(unsigned long long)ie_requests,(unsigned long long)ie_full,
      (unsigned long long)ie_delta_updates,(unsigned long long)ie_copies,
      (unsigned long long)ie_children,(unsigned long long)ie_quiet,(unsigned long long)ie_capture,
      (unsigned long long)ie_promotion,(unsigned long long)ie_seed,(unsigned long long)ie_verified,
      (unsigned long long)ie_cache_reads,(unsigned long long)ie_qrequests,(unsigned long long)ie_ep,
      (unsigned long long)ie_castle,sizeof(IEOriginalNodeLayout),sizeof(PreparedNode),sizeof(OrderedMove));
  }
#define IE_DIAG(...) do { __VA_ARGS__; } while(false)
#else
#define IE_DIAG(...) do {} while(false)
#endif
  ChessEvalCentipawns ie_full_eval(const PositionSnapshot &s) {
    IE_DIAG(if(ie.trace)++ie_full);
    return evaluator.evaluate(s110_eval_snapshot(core,position,s));
  }
  std::size_t ie2_index() const {
    if(history.size()<root_history_size || history.size()-root_history_size>=66)
      throw std::logic_error("IE2 invalid recursion index");
    return history.size()-root_history_size;
  }
  void ie2_seed(const PreparedNode &node) {
    auto &state=ie_frames.c1[ie2_index()];
    if(state.valid())return;
    const PreparedView view(node);
    const auto ref=ie_full_eval(view);
    state=detail::ie2::seed(view.squares());
    if(state.score()!=ref)throw std::logic_error("IE2 initial C1 mismatch");
    IE_DIAG(if(ie.trace)++ie_seed);
  }
  void ie2_update(const PreparedNode &node,const PreparedNode &parent,const OrderedMove &m) {
    const auto i=ie2_index();
    if(!i || !ie_frames.c1[i-1].valid())throw std::logic_error("IE2 missing parent state");
    const PreparedView view(parent);
    auto &state=ie_frames.c1[i];
    state=detail::ie2::advance(ie_frames.c1[i-1],view.squares(),m.text.native_move());
    IE_DIAG(if(ie.trace)++ie_delta_updates);
    IE_DIAG(if(ie.verify) {
      const PreparedView child_view(node);
      const auto rebuilt=detail::ie2::seed(child_view.squares());
      if(state.base!=rebuilt.base || state.mg!=rebuilt.mg || state.eg!=rebuilt.eg || state.phase!=rebuilt.phase ||
         state.score()!=evaluator.evaluate(s110_eval_snapshot(core,position,child_view)))
        throw std::logic_error("IE2 incremental C1 mismatch");
      if(ie.trace)++ie_verified;
    });
  }
  void lpst_seed(const PreparedNode& node) {
    auto &s=ie_frames.lpst[ie2_index()];if(s.valid())return;
    const PreparedView view(node);const auto ref=ie_full_eval(view);
    s=detail::lpst::seed(view.squares());
    if(s.score()!=ref)throw std::logic_error("LPST seed mismatch");
    IE_DIAG(if(ie.trace)++ie_seed);
  }
  void lpst_update(const PreparedNode& node,const PreparedNode& parent,const OrderedMove& m) {
    const auto i=ie2_index();if(!i||!ie_frames.lpst[i-1].valid())throw std::logic_error("LPST missing parent");
    const PreparedView view(parent);auto &s=ie_frames.lpst[i];
    s=detail::lpst::advance(ie_frames.lpst[i-1],view.squares(),m.text.native_move());
    IE_DIAG(if(ie.trace)++ie_delta_updates);
    IE_DIAG(if(ie.verify){const PreparedView cv(node);const auto rebuilt=detail::lpst::seed(cv.squares());
      if(!s.equals(rebuilt)||s.score()!=evaluator.evaluate(s110_eval_snapshot(core,position,cv)))throw std::logic_error("LPST incremental mismatch");
      if(ie.trace)++ie_verified;});
  }
  void ie_update(PreparedNode &node,const PreparedNode &parent,const OrderedMove &m) {
    if(ie_zero_delta(m)) {
      node.ie_score=parent.ie_score;
      IE_DIAG(if(ie.trace)++ie_copies);
    } else {
      node.ie_score=parent.ie_score+ie_delta(ie,parent,m);
      IE_DIAG(if(ie.trace)++ie_delta_updates);
    }
    IE_DIAG(if(ie.verify) {
      const PreparedView view(node);
      if(node.ie_score!=evaluator.evaluate(s110_eval_snapshot(core,position,view)))
        throw std::logic_error("IE1 incremental material mismatch");
      if(ie.trace)++ie_verified;
    });
  }
  ChessEvalCentipawns ie_static(PreparedNode &node,const PositionSnapshot &s,bool q) {
#ifdef CELAB_IE4_CERTIFIED_SHA
    if(ie4.active()) {
      const auto ply=ie2_index();
      if(ply && ie4.direct_ready()) {
#if CELAB_IE4_VERIFY
        const auto snapshot=s110_eval_snapshot(core,position,s);
        return ie4.evaluate_ready(ply,s.side_to_move(),&snapshot);
#else
        return ie4.evaluate_ready(ply,s.side_to_move(),nullptr);
#endif
      }
      return ie4.evaluate(ply,s110_eval_snapshot(core,position,s));
    }
#endif
    if(!ie.mode)return evaluator.evaluate(s110_eval_snapshot(core,position,s));
    IE_DIAG(if(ie.trace){++ie_requests;if(q)++ie_qrequests;});
    if(ie.mode==6) {lpst_seed(node);IE_DIAG(if(ie.trace)++ie_cache_reads);return ie_frames.lpst[ie2_index()].score();}
    if(ie.mode==5) {
      ie2_seed(node);
      IE_DIAG(if(ie.trace)++ie_cache_reads);
      return ie_frames.c1[ie2_index()].score();
    }
    if(node.ie_score==INT32_MIN)node.ie_score=ie_full_eval(s);
    else { IE_DIAG(if(ie.trace)++ie_cache_reads); }
    return node.ie_score;
  }
  void poll() const {
    detail::tt_poll(cancellation);
  }
  std::vector<OrderedMove> &moves(PreparedNode &prepared, bool hints) {
    poll();
    auto &result = prepared.legal;
    // Iterative-deepening root preparation is reused with canonical reset.
    // Fresh lists remain canonical; previously ordered nodes may not.
    // C4.6a isolated experiment: native generator/hint/PV order is already
    // deterministic for identical histories. Do not re-sort native moves into
    // historical lexical UCI order at each visit. Keep generic adapter policy.
    if (!result.empty() && result.front().text.native()) {
      // No canonical sorting, sortedness scan, or UCI-text materialization.
      // Previous-PV, persistent-ordering and TT hints still apply below.
    } else {
      const auto by_text=[](const auto &a,const auto &b){return a.text<b.text;};
      if (!std::is_sorted(result.begin(),result.end(),by_text))
        std::sort(result.begin(),result.end(),by_text);
    }
    if (hints) {
      if (ordering) {
        if (ordering_records()) ordering->prepare(ordering_node,result);
        ordering->apply(ordering_node,result,[&]{poll();});
      }
      prefer_previous(result);
    }
    return result;
  }
  void prefer_previous(std::vector<OrderedMove> &result) {
    if (previous) {
      std::vector<std::string> preferred;
      if (path.empty()) {
        for (const auto &v : previous->multipv)
          if (v.decision.kind == DecisionKind::play)
            preferred.push_back(v.decision.move);
      } else {
        const auto &pv = previous->best.principal_variation;
        if (path.size() < pv.size() &&
            std::equal(path.begin(), path.end(), pv.begin(),
                [](const auto &a,const auto &b){return a==b;}))
          preferred.push_back(pv[path.size()]);
      }
      auto dest = result.begin();
      for (const auto &text : preferred) {
        poll();
        auto found = std::find_if(dest, result.end(),
                                  [&](const auto &m) { return m.text == text; });
        if (found != result.end()) {
          std::rotate(dest, found, found + 1);
          ++dest;
        }
      }
    }
  }
  std::size_t count(const RepetitionSignature &s) const {
    poll();
    detail::Timer count_timer(detail::audit.enabled ? &detail::audit.count_ns : nullptr);
    if (detail::audit.enabled) ++detail::audit.counts;
    std::size_t n = 0;
    for (const auto &entry : history) {
      poll();
      n += entry == s;
    }
    return n;
  }
  void invalidate_inner_batch(PreparedNode &parent) noexcept {
    if (parent.mode != PreparationMode::native_inner_batch) return;
    detail::invalidate_native_move_batch(*parent.batch);
    for (auto &move : parent.legal) move.move.reset();
  }
  const Move &executable(PreparedNode &parent, OrderedMove &move) {
    if (parent.mode != PreparationMode::native_inner_batch) return move.executable();
    poll();
    if (!move.move) {
      move.move = detail::materialize_native_batch_member(
          core, position, *parent.batch, move.native_ordinal);
      poll();
    }
    return move.executable();
  }
  template <class F> auto child(PreparedNode &parent, OrderedMove &m, F f,
                                PreparationPurpose purpose = PreparationPurpose::eager) {
    poll();
    const bool track_path = previous != nullptr;
    try {
    // Eager initialization is deferred until the first actual root descent,
    // after the established terminal/cancellation checks, while board is parent.
    if(ie.mode==6) lpst_seed(parent);
    if(ie.mode==5) ie2_seed(parent);
    if(ie.mode==1 && parent.ie_score==INT32_MIN) {
      const PreparedView view(parent);
      parent.ie_score=ie_full_eval(view);
      IE_DIAG(if(ie.trace)++ie_seed);
    }
    auto visit = [&] {
      // A child inherits the parent flag until terminal() observes its count.
      // Synthetic claim-only lookahead never consumes the flag or descends.
      detail::RestoreDuplicateFlag duplicate_frame(has_duplicate);
#if defined(CHESS_LAB_ORDERING_B2)
      // Below the retained B2 frontier, the invalid index is absorbing.
      // The enclosing valid frame restores its index and ply on unwind.
      std::optional<detail::OrderingFrame> ordering_frame;
      if (ordering_records())
        ordering_frame.emplace(ordering,ordering_node,ordering_ply,m.text,purpose==PreparationPurpose::search_inner);
#else
      detail::OrderingFrame ordering_frame(ordering,ordering_node,ordering_ply,m.text);
#endif
      if (track_path) path.push_back(m.text); // Binary for native, no UCI conversion.
      if (history.size() < root_history_size ||
          history.size() - root_history_size >= recycled_moves.size())
        throw std::logic_error("search recursion exceeds move-storage frames");
      auto &spare = recycled_moves[history.size() - root_history_size];
      std::optional<PreparedNode> prepared;
      auto *snapshot_spare=native_chess_core(core)
          ? &recycled_snapshots[history.size()-root_history_size] : nullptr;
      ReclaimPreparedMoves reclaim{prepared,spare,snapshot_spare};
      try {
        std::optional<std::span<const RepetitionSignature>> leaf_history;
        if (purpose == PreparationPurpose::search_horizon)
          leaf_history.emplace(history);
        const auto preparation_start=detail::audit.enabled?detail::audit_clock():0;
        if (t13a_mode() == 2 && purpose == PreparationPurpose::search_inner &&
            cache && cache->numeric() && native_chess_core(core))
          prepared.emplace(prepare_deferred_inner(core,position,&cancellation,&spare,snapshot_spare));
        else
          prepared.emplace(prepare_node(core, position, &cancellation, leaf_history,
              purpose == PreparationPurpose::search_horizon && cache, has_duplicate,
              purpose == PreparationPurpose::search_inner, &spare,snapshot_spare));
        if(detail::audit.enabled)prepared->audit_prepare_ns=detail::audit_clock()-preparation_start;
        history.push_back(prepared->repetition);
      } catch (...) {
        if (track_path) path.pop_back();
        throw;
      }
      using T = decltype(f(*prepared));
      std::optional<T> result;
      try {
#ifdef CELAB_IE4_CERTIFIED_SHA
        if(ie4.active()) {
          const PreparedView view(parent);
          const auto dirty=detail::ie4_dirty(view.squares(),m.text.native_move());
          if(ie4.needs_snapshot(dirty)) {
            const PreparedView child(*prepared);
            const auto snapshot=s110_eval_snapshot(core,position,child);
            ie4.record(ie2_index(),dirty,&snapshot);
          } else ie4.record(ie2_index(),dirty,nullptr);
        }
#endif
        if(ie.mode) {
          IE_DIAG(if(ie.trace) {
            ++ie_children;
            const auto kind=m.text.native_move().kind();
            if(ie_zero_delta(m))++ie_quiet;
            if(m.capture || kind==detail::NativeBinaryMove::en_passant)++ie_capture;
            if(kind==detail::NativeBinaryMove::promotion)++ie_promotion;
            if(kind==detail::NativeBinaryMove::en_passant)++ie_ep;
            if(kind==detail::NativeBinaryMove::castling)++ie_castle;
          });
          if(ie.mode==1)ie_update(*prepared,parent,m);
          else if(ie.mode==6)lpst_update(*prepared,parent,m);
          else ie2_update(*prepared,parent,m);
        }
        result.emplace(f(*prepared));
      } catch (...) {
        history.pop_back();
        if (track_path) path.pop_back();
        throw;
      }
      history.pop_back();
      if (track_path) path.pop_back();
      return std::move(*result);
    };
    if (parent.mode == PreparationMode::native_inner_batch) {
      // Match the two cancellation boundaries around original materialization.
      poll();
      poll();
      return with_native_batch_move(core, position, *parent.batch, m.native_ordinal, visit);
    }
    return with_move(core, position, executable(parent, m), visit);
    } catch (...) {
      invalidate_inner_batch(parent);
      throw;
    }
  }
  std::optional<Line> terminal(std::uint64_t ply, const PreparedNode &prepared) {
    const PreparedView s(prepared);
    // This adapter's legal list has already established terminal move
    // availability. Synthetic test adapters retain their independent status.
    auto status = native_chess_core(core)
        ? (prepared.legal_count() == 0
              ? (core.in_check(position) ? PositionStatus::checkmate
                                         : PositionStatus::stalemate)
              : PositionStatus::ongoing)
        : core.status(position);
    bool white = s.side_to_move() == Side::white;
    auto terminal = [](SearchScore score, TerminalOutcome outcome) {
      return Line{score,
                  {DecisionKind::terminal, {}, outcome},
                  {},
                  PVEnd::terminal,
                  {}};
    };
    if (status == PositionStatus::checkmate)
      return terminal(
          white ? SearchScore::black_mate(ply) : SearchScore::white_mate(ply),
          white ? TerminalOutcome::black_win : TerminalOutcome::white_win);
    if (status == PositionStatus::stalemate ||
        core.known_dead_position(position))
      return terminal(SearchScore::finite(0), TerminalOutcome::draw);
    const auto occurrences = [&] {
      if (prepared.mode == PreparationMode::native_claim_free_leaf) {
        poll(); // Preserve cancellation at the original counting boundary.
        return std::size_t{1}; // Certified absent before this child was pushed.
      }
      return count(history.back());
    }();
    has_duplicate = has_duplicate || occurrences >= 2;
    // Earlier mate/stalemate/dead returns cannot annotate or descend.
    if (occurrences >= 5 || s.halfmove_clock() >= 150)
      return terminal(SearchScore::finite(0), TerminalOutcome::draw);
    return {};
  }
  void annotate_claims(PreparedNode &prepared) {
    if (prepared.claims_ready || !native_chess_core(core)) return;
    prepared.claims_ready = true;
    const PreparedView s(prepared);
    prepared.claim_now_threefold = count(history.back()) >= 3;
    prepared.claim_now_fifty = s.halfmove_clock() >= 100;
    if (prepared.claim_now_threefold || prepared.claim_now_fifty) return;
    // Distinct supplied history and this clock exclude all native claims.
    if (!has_duplicate && s.halfmove_clock() < 99) return;
    // For an intended threefold claim, the destination must already occur
    // twice. Avoid all hypothetical child work when this is impossible.
    const bool repeated_target = has_duplicate;
    std::optional<detail::RepeatedClaimTargets> targets;
    if (repeated_target)
      targets.emplace(history, prepared.repetition, [&] { poll(); });
    for (auto &m : prepared.legal) {
      poll();
      m.claim_fifty = s.halfmove_clock() == 99 && !m.pawn_move && !m.capture;
      if (repeated_target) {
        if (!targets->possible(prepared.repetition, m.text, m.legal_ep, m.capture,
                               [&] { poll(); }) &&
            detail::native_try_skip_claim_probe(core, position, prepared.batch.get(),
                                               m.native_ordinal, m.move.get()))
          continue;
        // Read-only lookahead. Never insert a hypothetical occurrence into
        // the actual history or the table's history-interning structure.
        std::unique_ptr<Move> materialized;
        const bool batched = prepared.mode == PreparationMode::native_horizon_batch;
        if (batched) {
          poll();
          materialized = detail::materialize_native_batch_member(
              core, position, *prepared.batch, m.native_ordinal);
          poll();
        }
        try {
          m.claim_threefold = with_move(core, position,
              batched ? *materialized : executable(prepared, m), [&] {
            // This once-per-prepared-node pass retains eligibility on the
            // move through every later reorder. Hypothetical identities do
            // not require child move lists or affect actual history/TT state.
            auto snapshot = core.snapshot(position);
            auto signature = snapshot_repetition(*snapshot);
            poll();
            if (auto ep = snapshot->en_passant_square(); ep &&
                detail::native_has_legal_en_passant(core, position))
              signature.legal_ep = ep;
            poll();
            return count(signature) >= 2;
          });
        } catch (...) {
          if (batched) detail::invalidate_native_move_batch(*prepared.batch);
          invalidate_inner_batch(prepared);
          throw;
        }
      }
    }
  }
  std::optional<Line> claim(PreparedNode &prepared) {
    poll();
    const PreparedView s(prepared);
    if (native_chess_core(core) && !has_duplicate && s.halfmove_clock() < 99)
      return {};
    auto &canonical_moves = prepared.legal;
    auto occurrences = native_chess_core(core)
        ? (prepared.claim_now_threefold ? 3U : 0U) : count(history.back());
    std::optional<Line> best;
    if (occurrences >= 3 || (native_chess_core(core)
                                 ? prepared.claim_now_fifty
                                 : s.halfmove_clock() >= 100))
      best = Line{SearchScore::finite(0),
                  {DecisionKind::claim_draw, {}},
                  {},
                  PVEnd::claim_draw,
                  {}};
    else
      for (auto &m : canonical_moves) {
        poll();
        // Preserve synthetic-adapter custom clock behavior: only the native
        // rules adapter derives intended claims from prepared metadata.
        bool eligible = native_chess_core(core)
            ? (m.claim_threefold || m.claim_fifty)
            : child(prepared, m, [&](PreparedNode &next) {
                return count(history.back()) >= 3 ||
                       PreparedView(next).halfmove_clock() >= 100;
              });
        if (eligible) {
          // Native generator order governs traversal, but the established
          // public tie-break among eligible draw claims remains lexical.
          if (!best || m.text < best->action.move)
            best = Line{SearchScore::finite(0),
                        {DecisionKind::claim_draw_with_intended_move, m.text.str()},
                        {},
                        PVEnd::claim_draw_with_intended_move,
                        m.text.str()};
          // Preserve generic adapters' exact first-eligible claim behavior.
          if (!native_chess_core(core)) break;
        }
      }
    return best;
  }

  // S1.0 reconstruction: tactical leaf stability, NOT a second main search.
  Line s11_quiesce(std::uint64_t ply, PreparedNode &prepared,
                   std::optional<SearchScore> alpha,
                   std::optional<SearchScore> beta,unsigned qply) {
    poll();
    ++stats.visited_nodes;
    if constexpr (s31_diagnostics) {
      if (ply > s31_max_ply) s31_max_ply = ply;
    }
    ++s11_qnodes;
    if(qply<s11_qhist.size())++s11_qhist[qply];
    if(auto end=terminal(ply,prepared))return std::move(*end);
    if(prepared.legal_count()==0)
      throw std::runtime_error("S1 ongoing node without legal moves");
    const PreparedView s(prepared);
    const bool white=s.side_to_move()==Side::white;
    const bool checked=core.in_check(position);
    if(!native_chess_core(core)||prepared.mode!=PreparationMode::native_claim_free_leaf)
      annotate_claims(prepared);
    std::optional<Line> best=claim(prepared);
    std::optional<ChessEvalCentipawns> s16_static;
    std::optional<SearchScore> s21_delta_bound;
    auto better=[&](SearchScore a,SearchScore b){return white?a>b:a<b;};
    auto update=[&] {
      if(!options.alpha_beta_enabled||!best)return false;
      if(white) {if(!alpha||best->score>*alpha)alpha=best->score;}
      else {if(!beta||best->score<*beta)beta=best->score;}
      return alpha&&beta&&*beta<=*alpha;
    };
    // qply>=64 is the emergency static approximation, including if in check.
    // Ordinary in-check nodes NEVER stand-pat (nor omit quiet evasions).
    if(!checked || ply>=64) {
      poll();++stats.evaluator_calls;
      const ChessEvalCentipawns raw=ie_static(prepared,s,true);
      if(q_policy.delta_enabled)s16_static=raw;
      auto score=SearchScore::finite(raw);
      if(!best||better(score,best->score))
        best=Line{score,{DecisionKind::play,{}},{},PVEnd::horizon,{}};
      if(ply>=64)++s11_emergency;
      if(update()) {++stats.alpha_beta_cutoffs;++s11_standpat_cutoffs;return *best;}
    }
    if(ply>=64 || (!checked&&qply>=8)) return *best;
    // S1.7a: only after ALL terminal/standpat/claim/depth exits, create
    // search candidates. A certified claim-free native leaf used ONE_MOVE_ONLY
    // up to this point.  In-check nodes need all legal evasions; in ordinary
    // nodes either CAPTURE or TACTICAL generation is sufficient.
    if(s17a_trace())++s17a_stage5;
    if(s17a_lazy() && prepared.mode==PreparationMode::native_claim_free_leaf) {
      prepared.batch=detail::prepare_native_qsearch_batch(
          core,position,checked,s17a_include_quiet_promotion());
      batch_ordered_moves_into(prepared.legal,core,position,*prepared.batch,
          &cancellation,s,nullptr);
      // Existing binary batch execution avoids heap Move construction.
      prepared.mode=PreparationMode::native_inner_batch;
      if(s17a_trace())++s17a_lazy_expansions;
    } else if(s17a_lazy() &&
              prepared.mode==PreparationMode::native_horizon_batch) {
      // Claim-/EP-sensitive horizon nodes already have a FULL native batch,
      // with valid native ordinals but NO materialized Move objects. Their
      // terminal/claim handling has completed above. The recursive QS child
      // executor accepts native_inner_batch; leaving native_horizon_batch
      // here would wrongly enter executable(parent,m) and throw.
      if(!prepared.batch)
        throw std::logic_error("S1.7a native horizon fallback missing batch");
      prepared.mode=PreparationMode::native_inner_batch;
      if(s17a_trace())++s17a_claim_fallbacks;
    } else if(s17a_lazy() && s17a_trace()) {
      // Synthetic adapters still use the old eager path with boxed Move.
      ++s17a_claim_fallbacks;
    }
    // Candidate ordering remains the same as filtering full legal moves;
    // checked nodes keep ALL evasions (including quiet promotions).
    std::vector<std::size_t> eligible;
    eligible.reserve(prepared.legal.size());
    for(std::size_t i=0;i<prepared.legal.size();++i) {
      const auto &m=prepared.legal[i];
      const bool promotion=m.text.size()==5;
      if(s17a_trace()) {
        ++s17a_generated;
        if(promotion) {
          if(m.capture)++s17a_capture_promo_generated;
          else ++s17a_quiet_promo_generated;
        }
      }
      const bool allowed=checked || m.capture ||
          (promotion && s17a_include_quiet_promotion());
      if(allowed) {
        eligible.push_back(i);
        if(s17a_trace() && promotion) {
          if(m.capture)++s17a_capture_promo_eligible;
          else ++s17a_quiet_promo_eligible;
        }
      } else if(s17a_trace() && promotion && !m.capture) {
        ++s17a_excluded_quiet_promo;
      }
    }
    // Index-only sorting preserves PreparedNode native certificates and
    // original list order for exact SEE ties. Quiet evasions always survive.
    if(s11_see_order_enabled() && (eligible.size()>1 || (q_policy.see_enabled || q_policy.delta_enabled))) {
      struct Entry {std::size_t i;int priority;};
      S17FNode see_node;
      S17HNode check_node;
      std::vector<Entry> rank;
      rank.reserve(eligible.size());
      for(auto i:eligible) {
        poll();const auto &m=prepared.legal[i];
        int priority=-100001; // Quiet evasion stays behind tactical moves.
        if(m.capture||m.text.size()==5) {
          // Delta pruning is deliberately BEFORE the potentially expensive
          // SEE calculation. No check evasion, promotion, EP, or checking
          // capture is discarded by this new rule.
          if(q_policy.delta_enabled && s16_static) {
            const auto &active_bound=white?alpha:beta;
            if(active_bound && active_bound->kind()==SearchScore::Kind::finite &&
               s16_delta_reject(q_policy,checked,m.capture,m.legal_ep,
                 m.text.size()==5,white,*s16_static,active_bound->value(),
                 s11_value(s.squares()[m.text.to()]))) {
              ++s16_delta_tested;
              if(check_node.check(s,m,core,position,0))++s16_delta_check_protected;
              else {
                ++s16_delta_pruned;
                s21_delta_bound=active_bound;
                continue;
              }
            }
          }
          auto t0=s11_trace_enabled()?std::chrono::steady_clock::now():
                 std::chrono::steady_clock::time_point{};
          if(s11_trace_enabled())s15_see_step_sink=&s15_see_recaptures;
          priority=see_node.see(s,m,core,position);
          s15_see_step_sink=nullptr;
          ++s11_see_calls;
          if(priority<0)++s11_see_negative;
          else if(priority==0)++s11_see_zero;
          else ++s11_see_positive;
          if(s11_trace_enabled())s11_see_ns+=static_cast<std::uint64_t>(
              std::chrono::duration_cast<std::chrono::nanoseconds>(
                 std::chrono::steady_clock::now()-t0).count());
        }
        if(s12_prune_candidate(q_policy,qply,checked,m,priority)) {
          ++s12_candidates;
          // Accepted SEE pruning does not protect checking captures; the
          // delta rule above does. Classify pruned checks only in diagnostics.
          {
            if(priority==0) ++s15_zero_pruned;
            if(m.legal_ep) ++s15_ep_pruned;
            if(s11_trace_enabled() &&
               check_node.check(s,m,core,position,1)) ++s15_check_pruned;
            ++s12_pruned;
            continue;
          }
        }
        rank.push_back({i,priority});
      }
      std::stable_sort(rank.begin(),rank.end(),[](const auto &a,const auto &b){
        return a.priority>b.priority;});

      eligible.resize(rank.size());
      for(std::size_t j=0;j<rank.size();++j)eligible[j]=rank[j].i;
      ++s11_sorted_nodes;
    }
    for(std::size_t j=0;j<eligible.size();++j) {
      poll();auto &m=prepared.legal[eligible[j]];
      ++s11_searched;
      if(m.capture)++s11_captures;
      if(m.text.size()==5) {
        ++s11_promotions;
        if(s17a_trace()) {
          if(m.capture)++s17a_capture_promo_searched;
          else ++s17a_quiet_promo_searched;
        }
      }
      if(m.legal_ep)++s11_ep;
      if(checked)++s11_evasions;
      auto line=child(prepared,m,[&](PreparedNode &next) {
        return s11_quiesce(ply+1,next,alpha,beta,qply+1);
      },s17a_lazy()?PreparationPurpose::search_horizon:PreparationPurpose::eager);
      if(!best||better(line.score,best->score)||
         (line.score==best->score&&!m.text.native()&&
           canonical_before({DecisionKind::play,m.text},best->action))) {
        line.action={DecisionKind::play,m.text};
        line.pv.prepend(m.text);
        best=std::move(line);
      }
      if(update()&&j+1<eligible.size()) {
        ++stats.alpha_beta_cutoffs;++s11_search_cutoffs;break;
      }
    }
    if(!best)throw std::logic_error("S1 qsearch lacks standpat/evasions/claim");
    // A delta-pruned move was not searched: the pruning bound, not the
    // weaker fail-soft value of the searched subset, is all we can claim.
    if (s21_delta_bound && (white ? best->score < *s21_delta_bound
                                  : best->score > *s21_delta_bound))
      best->score=*s21_delta_bound;
    return *best;
  }
  // exact=true is used only with an unbounded window. An ordered child can
  // return a bound on equality. Re-search promising/canonically earlier ties
  // with a full window and exact PV before letting them become publishable.
  Line node(int depth, std::uint64_t ply, PreparedNode &prepared,
            std::optional<SearchScore> alpha, std::optional<SearchScore> beta,
            bool exact = false,
            bool root_play_only = false) {
    poll();
    if(depth==0 && s11_quiescence_enabled())
      return s11_quiesce(ply,prepared,alpha,beta,0);
    const bool s31_exact_request = exact;
    const auto audit_node_start=detail::audit.enabled?detail::audit_clock():0;
    std::uint64_t audit_preprobe_ns=0;
    // Outside the previous-PV prefix all descendants retain M3's canonical
    // order, so a full-window traversal already supplies its canonical PV.
    // Only a subtree that can actually receive a hint needs tie refinement.
    if (exact && !cache && (!ordering || !ordering->can_reorder(ordering_node))) {
      const auto *pv = previous ? &previous->best.principal_variation : nullptr;
      exact = pv && path.size() < pv->size() &&
              std::equal(path.begin(), path.end(), pv->begin());
    }
    ++stats.visited_nodes;
    if constexpr (s31_diagnostics) {
      if (ply > s31_max_ply) s31_max_ply = ply;
    }
    const bool raw_leaf = prepared.mode == PreparationMode::native_claim_free_leaf;
    assert(!raw_leaf || (depth == 0 && native_chess_core(core)));
    assert(prepared.mode != PreparationMode::native_horizon_batch ||
           (depth == 0 && native_chess_core(core) && prepared.batch));
    assert(prepared.mode != PreparationMode::native_inner_batch ||
           (depth > 0 && native_chess_core(core) && prepared.batch));
    assert(prepared.mode != PreparationMode::native_inner_deferred ||
           (depth > 0 && native_chess_core(core) && prepared.batch));
    const auto original_alpha = alpha, original_beta = beta;
    const PreparedView view(prepared);
    const auto *s = &view;
    // This cache is scoped to a single node; children cannot overwrite it.
    // A TT hash is computed only if this node actually probes or stores.
    std::optional<std::uint64_t> node_tt_hash;
    // Compute only on a real TT operation, once per node. At each call the
    // current board is this frame's board (children have been undone).
    // Synthetic adapters retain TTSession's exact-signature hash fallback.
    auto tt_hash_for_node = [&]() -> std::optional<std::uint64_t>* {
      if (!node_tt_hash && cache->enabled() && native_chess_core(core)) {
        detail::Timer timer(detail::audit.enabled?&detail::audit.hash_ns:nullptr);
        if(detail::audit.enabled)++detail::audit.hashes;
        node_tt_hash = detail::native_tt_repetition_key(core,position,history.back().legal_ep);
      }
      return &node_tt_hash;
    };
    auto finish = [&](Line line) {
      if (ordering_records() && depth > 0) ordering->seal(ordering_node);
      if (cache && !root_play_only && raw_leaf && !cache->numeric()) poll(); // Preserve hint-only skipped store boundary.
      // T1.1d.2 C: depth-zero numeric scores are not written to the TT.
      // Keep existing positive-depth and hint-only storage semantics.
      if (cache && !root_play_only && (!raw_leaf || cache->numeric()) &&
          (!cache->numeric() || depth > 0)) {
        poll();
        cache->store(history.back(), depth, line.score,
          detail::classify_bound(line.score, original_alpha, original_beta),
          line.action, ply, *s, tt_hash_for_node());
      }
      return line;
    };
    // On native inner nodes mode 2 tests the terminal/draw guard before
    // expanding the already-generated native batch. Only a provably
    // claim-free node may return directly from the early numeric TT probe.
    bool terminal_checked = false;
    std::optional<detail::TTProbe> preprobe;
    if (prepared.mode == PreparationMode::native_inner_deferred) {
      if (auto end = terminal(ply,prepared)) return finish(std::move(*end));
      terminal_checked = true;
      if (prepared.legal_count() == 0)
        throw std::runtime_error("ongoing node has no legal moves");
      if (!root_play_only && cache && cache->numeric() &&
          !has_duplicate && s->halfmove_clock() < 99) {
        if (!evaluator.usable()) throw EvaluationError("evaluator is quarantined");
        poll();
        if(detail::audit.enabled)audit_preprobe_ns=detail::audit_clock()-audit_node_start;
        preprobe.emplace(cache->probe(history.back(),depth,ply,*s,tt_hash_for_node()));
        ++t13a_counts.early_probes;
        poll();
        if (preprobe->score && !exact) {
          const bool exact_return=preprobe->bound==detail::TTBound::exact;
          const bool bound_return=!exact_return &&
            ((preprobe->bound==detail::TTBound::lower && beta && *preprobe->score >= *beta) ||
             (preprobe->bound==detail::TTBound::upper && alpha && *preprobe->score <= *alpha));
          if (exact_return || bound_return) {
            // Terminal adjudication and actual repetition-count updates already
            // happened above; available claims have been proven absent.
            // C4.5: the private TT can now retain a native 16-bit hint.
            // An early numeric return must account for that hint just as the
            // ordinary TT probe path does. Do not materialize a UCI string.
            const bool legal_preprobe_hint = preprobe->native_hint
                ? (native_chess_core(core) && detail::native_batch_contains(
                       core, position, *prepared.batch, preprobe->native_hint->native_bits()))
                : (!preprobe->hint.empty() &&
                   detail::native_has_legal_uci_hint(core, position, preprobe->hint));
            if (legal_preprobe_hint)
              ++stats.transposition.hint_hits;
            if (ordering_records()) ordering->prepare(ordering_node,prepared.legal);
            if (bound_return) {
              ++stats.alpha_beta_cutoffs;
              ++stats.transposition.bound_cutoffs;
              ++t13a_counts.early_bound_returns;
            } else ++t13a_counts.early_exact_returns;
            if (detail::audit.enabled) {
              auto &row=detail::audit.depth[detail::bin(depth)];
              if (bound_return) ++row.bound_returns; else ++row.exact_returns;
              row.preprobe_return_ns+=audit_preprobe_ns;
              row.prepare_return_ns+=prepared.audit_prepare_ns;
            }
            cache->reward(*preprobe);
            return finish({*preprobe->score, preprobe->internal_decision.value(), {}, PVEnd::horizon, {}});
          }
        }
        ++t13a_counts.early_nonreturns;
      }
      expand_deferred_inner(prepared,core,position,&cancellation);
    }
    const bool defer_order = t13a_mode() != 0 && depth > 0 &&
        cache && cache->numeric() && !root_play_only;
    if (defer_order) ++t13a_counts.deferred_order_nodes;
    // Leaves are canonical already; positive-depth ordering can be postponed
    // until a numeric hit is known to be unusable.
    if (depth == 0) poll();
    auto &moves_here = depth == 0 ? prepared.legal :
        (defer_order ? prepared.legal : moves(prepared, false));
    if (!terminal_checked) {
      if (auto end = terminal(ply, prepared)) return finish(std::move(*end));
    }
    if (prepared.legal_count() == 0)
      throw std::runtime_error("ongoing node has no legal moves");
    if (!root_play_only && !raw_leaf) annotate_claims(prepared);
    auto best = root_play_only || raw_leaf ? std::optional<Line>{} : claim(prepared);
    if (depth > 0 && !defer_order) {
      if (ordering) {
        if (ordering_records()) ordering->prepare(ordering_node,moves_here);
        ordering->apply(ordering_node,moves_here,[&]{poll();});
      }
      prefer_previous(moves_here);
    }
    std::optional<detail::SearchMoveIdentity> deferred_hint;
    // The validated native hint may remain in the same slot after ordering.
    std::size_t deferred_hint_index = moves_here.size();
    std::optional<detail::SearchMoveIdentity> s31_tt_hint;
#if defined(CELAB_H2_POLICY) && CELAB_H2_POLICY >= 1 && CELAB_H2_POLICY <= 4
    bool h2_legal_tt_hint=false;
#endif
    auto tt_finish=[&](Line line) {
      if (defer_order) {
        ++t13a_counts.order_skipped_returns;
        if (ordering_records()) ordering->prepare(ordering_node,moves_here);
      }
      return finish(std::move(line));
    };
    if (raw_leaf && cache && !root_play_only && !cache->numeric()) {
      if (!evaluator.usable()) throw EvaluationError("evaluator is quarantined");
      poll();
    }
    // T1.1d.2: depth-zero numeric TT probes cannot avoid recursive search.
    // Hint-only and all positive-depth lookup behavior remain unchanged.
    if (cache && !root_play_only && (!raw_leaf || cache->numeric()) &&
        (!cache->numeric() || depth > 0)) {
      if (!evaluator.usable()) throw EvaluationError("evaluator is quarantined");
      poll();
      if(detail::audit.enabled)audit_preprobe_ns=detail::audit_clock()-audit_node_start;
      auto hit = preprobe ? std::move(*preprobe) :
          cache->probe(history.back(), depth, ply, *s, tt_hash_for_node());
      if (!hit.hint.empty() || hit.native_hint) {
        if (raw_leaf) {
          // The table may still report a move hint for a previously searched
          // position. Preserve the exact legal-hint statistic without constructing
          // a complete boxed/sorted/encoded batch. Depth zero never reorders.
          if (hit.native_hint
              ? (native_chess_core(core) && detail::native_has_legal_move_identity(
                    core,position,hit.native_hint->native_bits()))
              : detail::native_has_legal_uci_hint(core, position, hit.hint))
            ++stats.transposition.hint_hits;
        } else {
          auto found = std::find_if(moves_here.begin(), moves_here.end(), [&](const auto &m) {
            return hit.native_hint ? m.text == *hit.native_hint : m.text == hit.hint;
          });
          if (found != moves_here.end()) {
#if defined(CELAB_H2_POLICY) && CELAB_H2_POLICY >= 1 && CELAB_H2_POLICY <= 4
            h2_legal_tt_hint=true;
#endif
            if (s31_enabled) s31_tt_hint=found->text;
            if (defer_order) {
              deferred_hint=hit.native_hint
                  ? *hit.native_hint : detail::SearchMoveIdentity(hit.hint);
              // Native legal identities are unique; preserve the original
              // first-match scan for generic/text hints.
              if (hit.native_hint && found->text.native())
                deferred_hint_index = static_cast<std::size_t>(found - moves_here.begin());
            } else if (depth > 0) std::rotate(moves_here.begin(), found, found + 1);
            ++stats.transposition.hint_hits;
          }
        }
      }
      poll();
      if (hit.score) {
        // Current, legally available draw claims take precedence over a
        // history-independent losing estimate. This applies to both exact
        // scores and alpha-beta bounds, and never trusts a cached claim action.
        const bool claim_dominates = best &&
          detail::cached_score_worse_than_claim(*hit.score, s->side_to_move());
        auto &audit_row=detail::audit.depth[detail::bin(depth)];
        auto audit_return=[&](bool bound) {
          if(!detail::audit.enabled)return;
          if(bound)++audit_row.bound_returns;else ++audit_row.exact_returns;
          audit_row.preprobe_return_ns+=audit_preprobe_ns;
          audit_row.prepare_return_ns+=prepared.audit_prepare_ns;
        };
        if(detail::audit.enabled && claim_dominates)++audit_row.claim_veto;
        if (hit.bound == detail::TTBound::exact) {
          if (claim_dominates) return tt_finish(*best);
          if (best && hit.internal_decision == std::optional<detail::PrivateDecision>(best->action))
            return tt_finish(*best); // exact zero, claim eligibility revalidated
          if (!exact || (depth == 0 && hit.internal_decision && hit.internal_decision->kind == DecisionKind::play)) {
            audit_return(false);
            cache->reward(hit); // actual numeric TT return, not just candidate hit
            return tt_finish({*hit.score, hit.internal_decision.value(), {}, PVEnd::horizon, {}});
          }
          if(detail::audit.enabled)++audit_row.pv_research;
          ++stats.transposition.pv_researches;
        } else if (!exact && !claim_dominates &&
            ((hit.bound == detail::TTBound::lower && beta && *hit.score >= *beta) ||
             (hit.bound == detail::TTBound::upper && alpha && *hit.score <= *alpha))) {
          ++stats.alpha_beta_cutoffs;
          ++stats.transposition.bound_cutoffs;
          audit_return(true);
          cache->reward(hit); // bound genuinely cut off the node
          return tt_finish({*hit.score, hit.internal_decision.value(), {}, PVEnd::horizon, {}});
        } else if(hit.bound!=detail::TTBound::exact && detail::audit.enabled && !claim_dominates) {
          ++audit_row.bound_noncutoff;
        }
      }
    }
    if (defer_order) {
      moves(prepared,false);
      if (ordering) {
        if (ordering_records()) ordering->prepare(ordering_node,moves_here);
        ordering->apply(ordering_node,moves_here,[&]{poll();});
      }
      prefer_previous(moves_here);
      if (deferred_hint) {
        // B2 and previous-PV rotations may have moved the hint. Reuse
        // its validated slot only when the native identity still matches.
        auto found = deferred_hint_index < moves_here.size() &&
                     moves_here[deferred_hint_index].text == *deferred_hint
            ? moves_here.begin() + deferred_hint_index
            : std::find_if(moves_here.begin(), moves_here.end(),
                [&](const auto &m) { return m.text == *deferred_hint; });
        if (found!=moves_here.end())
          std::rotate(moves_here.begin(),found,found+1);
      }
    }
    bool white = s->side_to_move() == Side::white;
    auto better = [&](SearchScore a, SearchScore b) {
      return white ? a > b : a < b;
    };
    if (depth == 0) {
      poll();
      ++stats.evaluator_calls;
      auto score =
          SearchScore::finite(ie_static(prepared,*s,false));
      if (!best || better(score, best->score))
        return finish({score, {DecisionKind::play, {}}, {}, PVEnd::horizon, {}});
      return finish(*best);
    }
    auto update = [&] {
      if (!options.alpha_beta_enabled || !best)
        return false;
      if (white) {
        if (!alpha || best->score > *alpha)
          alpha = best->score;
      } else {
        if (!beta || best->score < *beta)
          beta = best->score;
      }
      return alpha && beta && *beta <= *alpha;
    };
    if (update()) {
      ++stats.alpha_beta_cutoffs;
      return finish(*best);
    }
    // Match the selective-search scope, excluding exact requests and claim-sensitive nodes.
    const bool s41_node = s41 && ply>0 && !root_play_only && !s31_exact_request &&
      !has_duplicate && s->halfmove_clock()<90 && (!best || best->action.kind==DecisionKind::play);
    bool s41_picked=false;
    if(s41_trace) {++s41_counts.nodes;if(s41_node)++s41_counts.eligible;}
#if defined(CELAB_H2_POLICY) && CELAB_H2_POLICY >= 1 && CELAB_H2_POLICY <= 4
    // The new heuristic runs only AFTER B2/previous-PV/TT ordering. Treat an
    // eligible B2/PV node as hinted even if the heuristic could potentially
    // find another move; this deliberately favors safety over coverage.
    // Do not ever touch synthetic-adapter move order or depth-zero leaves.
    const bool h2_active_depth = (CELAB_H2_POLICY==2 || CELAB_H2_POLICY==4) || depth==1;
    const bool h2_prev_pv = previous && (path.empty() ?
      !previous->multipv.empty() :
      (path.size()<previous->best.principal_variation.size() &&
       std::equal(path.begin(),path.end(),previous->best.principal_variation.begin())));
    const bool h2_existing_hint = h2_legal_tt_hint || h2_prev_pv ||
      (ordering && ordering->can_reorder(ordering_node));
    bool s41_h2_preferred=false;
    if (h2_active_depth && !h2_existing_hint && moves_here.size()>1 &&
        moves_here.front().text.native()) {
      std::size_t candidate=moves_here.size();
#if CELAB_H2_POLICY == 1 || CELAB_H2_POLICY == 2
      if (ply<h2_killer_valid.size() && h2_killer_valid[ply]) {
        for(std::size_t k=0;k<moves_here.size();++k) {
          const auto &m=moves_here[k];
          if (!m.capture && !h2_promotion(m) && m.text==h2_killer[ply]) {
            candidate=k;
            break;
          }
        }
      }
#else
      // At unhinted native nodes no PV/TT/B2 reorder has invalidated the
      // generation-time indexes. A single cached lookup replaces the scan.
      const auto &h2c11=prepared.h2c11;
      const auto index=h2c11.first_promotion!=H2C11Candidates::missing
          ? h2c11.first_promotion : h2c11.chosen_capture;
      if (index!=H2C11Candidates::missing) {
        if (index>=moves_here.size())
          throw std::logic_error("H2-C1.1 cached move index is out of range");
        candidate=index;
      }
#endif
      // H2 at index zero is still a preference, not an invitation to reorder.
      s41_h2_preferred=candidate<moves_here.size();
      // Rotate a single candidate to the first slot. All other moves retain
      // native relative ordering; unlike a swap, only the selected move moves.
      if (candidate>0 && candidate<moves_here.size())
        std::rotate(moves_here.begin(),moves_here.begin()+candidate,
                    moves_here.begin()+candidate+1);
    }
    // Preserve even a conservative B2/PV eligibility gate, and H2's chosen move.
    // At deeper nodes also preserve an existing tactical first move.
    if(s41_node && !h2_existing_hint && !s41_h2_preferred && moves_here.size()>1 &&
       s41_quiet(moves_here.front())) {
      if(s41_trace){++s41_counts.scans;s41_counts.examined+=moves_here.size();}
      const auto chosen=s41_choose(*s41,white,moves_here);
      if(chosen<moves_here.size()) {
        s41_picked=true;
        if(s41_trace) {++s41_counts.positive;if(chosen)++s41_counts.rotated;}
        if(chosen)std::rotate(moves_here.begin(),moves_here.begin()+chosen,moves_here.begin()+chosen+1);
      }
    }
#endif
    const bool pvs = depth > 1 && options.alpha_beta_enabled &&
                     native_chess_core(core);
    // Only iterative single-PV native searches enable this experiment.
    // Never reduce an exact/PV request, root, evasion, or claim-sensitive node.
    const bool s31_node = s31_enabled && pvs && depth >= 3 && ply > 0 &&
        !root_play_only && !s31_exact_request && !has_duplicate &&
        s->halfmove_clock() < 90 && !core.in_check(position);
    const auto *s31_previous_pv = s31_node && previous &&
        path.size() < previous->best.principal_variation.size() &&
        std::equal(path.begin(),path.end(),previous->best.principal_variation.begin())
        ? &previous->best.principal_variation : nullptr;
    for (std::size_t i = 0; i < moves_here.size(); ++i) {
      auto &m = moves_here[i];
      poll();
      auto child_alpha = alpha, child_beta = beta;
      bool refined = false;
      bool direct_exact = exact && (!options.alpha_beta_enabled || (!alpha && !beta));
      const bool scout = pvs && i != 0 && m.text.native() && best &&
          best->action.kind == DecisionKind::play &&
          s21_scout_window(white, best->score, child_alpha, child_beta);
      // A one-ply reduction is allowed only with an existing narrow window,
      // including a newly created PVS scout. Both score edges must be finite.
      const bool s31_eligible = s31_node && i >= 3 && m.text.native() &&
          !m.capture && !m.legal_ep && !m.claim_threefold && !m.claim_fifty &&
          m.text.native_move().kind()!=detail::NativeBinaryMove::promotion &&
          (!s31_tt_hint || m.text!=*s31_tt_hint) &&
          (!s31_previous_pv || !(m.text==(*s31_previous_pv)[path.size()])) &&
          best && best->action.kind==DecisionKind::play &&
          best->score.kind()==SearchScore::Kind::finite &&
          child_alpha && child_beta &&
          child_alpha->kind()==SearchScore::Kind::finite &&
          child_beta->kind()==SearchScore::Kind::finite &&
          static_cast<std::int64_t>(child_beta->value())-child_alpha->value()==1;
      bool s31_reduced = false;
      // All S3.1 protections remain; the schedule is evaluated only for eligible moves.
      const int s32_r = s31_eligible ? (s32_dynamic ? s32_reduction(depth,i+1) : 1) : 0;
      auto line = child(prepared, m, [&](PreparedNode &next) {
        // Check detection uses the actual made move, not a geometric guess.
        // depth>=3 ensures both reduced and normal children are inner nodes.
        if (s31_eligible) {
          if (!core.in_check(position)) {
            s31_reduced = true;
            if constexpr (s31_diagnostics) {
              ++s31_attempted; ++s32_attempted[s32_r];
            }
            return node(depth - 1 - s32_r, ply + 1, next, child_alpha, child_beta, false);
          }
          if constexpr (s31_diagnostics) ++s31_check_protected;
        }
        return node(depth - 1, ply + 1, next, child_alpha, child_beta, direct_exact);
      }, depth == 1 ? (s11_quiescence_enabled() ? (s17a_lazy() ? PreparationPurpose::search_horizon : PreparationPurpose::eager) : PreparationPurpose::search_horizon) : PreparationPurpose::search_inner);
      // A reduced child cannot improve the incumbent, produce a cutoff, or
      // establish a mate/claim/terminal continuation without a full-depth retry.
      // Keep the existing PVS and exact-PV refinement after that retry.
      bool s31_accepted_reduction = false;
      if (s31_reduced) {
        if (better(line.score,best->score) ||
            line.score.kind()!=SearchScore::Kind::finite ||
            line.end!=PVEnd::horizon || line.action.kind!=DecisionKind::play) {
          if constexpr (s31_diagnostics) {
            ++s31_researched; ++s32_researched[s32_r];
          }
          line = child(prepared,m,[&](PreparedNode &next) {
            return node(depth - 1, ply + 1, next, child_alpha, child_beta, direct_exact);
          },PreparationPurpose::search_inner);
        } else {
          s31_accepted_reduction = true;
          if constexpr (s31_diagnostics) ++s31_accepted;
        }
      }
      // A scout that crosses the incumbent is only a bound. Re-search at the
      // original window, even for an apparent cutoff. Existing exact-PV
      // refinement below remains responsible for publishing an exact line.
      // Native equal scores retain the incumbent; synthetic ties never scout.
      if (scout && better(line.score, best->score)) {
        child_alpha = alpha;
        child_beta = beta;
        line = child(prepared, m, [&](PreparedNode &next) {
          return node(depth - 1, ply + 1, next, child_alpha, child_beta, direct_exact);
        }, PreparationPurpose::search_inner);
      }
      detail::PrivateDecision action{DecisionKind::play,m.text};
      // C4.6b experiment: native first-encounter tie policy. An alpha-beta
      // bound equal to the incumbent does not certify that a later lexical
      // predecessor has the same exact minimax score. Never replace on equal
      // scores for native moves; preserve synthetic canonical tie semantics.
      auto competitive = [&] {
        return !best || better(line.score, best->score) ||
               (line.score == best->score && !m.text.native() &&
                canonical_before(action, best->action));
      };
      bool improved = false;
      if (competitive()) {
        if (exact && !direct_exact) {
          refined = true;
          if (ordering) ordering->refinement();
          line = child(prepared, m, [&](PreparedNode &next) {
            return node(depth - 1, ply + 1, next, {}, {}, true);
          }, depth == 1 ? (s11_quiescence_enabled() ? (s17a_lazy() ? PreparationPurpose::search_horizon : PreparationPurpose::eager) : PreparationPurpose::search_horizon) : PreparationPurpose::search_inner);
        }
        if (competitive()) {
          line.action = std::move(action);
          line.pv.prepend(m.text);
          best = std::move(line);
          improved = true;
        }
      }
      if (ordering_records()) {
        const bool score_exact = !s31_accepted_reduction && (!options.alpha_beta_enabled || refined ||
          detail::classify_bound(line.score,child_alpha,child_beta)==detail::TTBound::exact);
        ordering->observe(ordering_node,m.text,score_exact?(improved?3:2):1,i+1);
      }
      const bool h2_should_cut = update() && i + 1 < moves_here.size();
#if defined(CELAB_H2_POLICY) && (CELAB_H2_POLICY == 1 || CELAB_H2_POLICY == 2)
      // Learn from ANY real quiet cutoff, including at hinted nodes, but do
      // not promote a learned move over a stronger PV/TT/B2 hint.
      if (h2_should_cut && ply<h2_killer_valid.size() &&
          m.text.native() && !m.capture && !h2_promotion(m)) {
        h2_killer[ply]=m.text;
        h2_killer_valid[ply]=true;
      }
#endif
      if (h2_should_cut) {
        if(s41_trace) {
          ++s41_counts.cutoffs;
          if(!i){++s41_counts.first_cutoffs;if(s41_picked)++s41_counts.picked_first_cutoffs;}
        }
        // Only an actually improving played quiet move, after all retries and
        // refinements, may earn a reward. Never train on TT/claim/QS returns.
        if(s41_node && improved && !s31_accepted_reduction && s41_quiet(m)) {
          s41->reward(white,m.text.from(),m.text.to(),depth);
          if(s41_trace)++s41_counts.rewards;
          if(i) {
            s42b_penalize_prior(*s41,white,moves_here,i,depth,
              s41_trace?&s41_counts.penalty_attempts:nullptr,
              s41_trace?&s41_counts.penalty_changes:nullptr);
          }
        }
        if (ordering_records()) {
          ordering->observe(ordering_node,m.text,4,i+1);
        }
        ++stats.alpha_beta_cutoffs;
        break;
      }
    }
    return finish(*best);
  }
};
#undef IE_DIAG
} // namespace
SearchResult search(const ChessCore &c, const Position &root,
                    const GameHistory &h, Evaluator &e, SearchOptions options) {
  auto start = std::chrono::steady_clock::now();
  SearchResult r;
  r.options = options;
  r.history_incomplete = !h.complete();
  try {
    r.evaluator_identity = e.identity();
    if (options.nominal_depth < 1 || options.nominal_depth > 64)
      throw std::invalid_argument("nominal depth must be in [1,64]");
    if (!h.matches_root(c, root))
      throw std::invalid_argument("history/root mismatch");
    if (!e.usable())
      throw EvaluationError("evaluator is quarantined");
    auto p = c.clone(root);
    Traversal t{c, *p, e, options, r.statistics, h.occurrences()};
    auto prepared = prepare_node(c, *p);
    auto line = t.node(options.nominal_depth, 0, prepared, {}, {});
    if (t.history != h.occurrences())
      throw std::runtime_error("unbalanced search history");
    r.status = line.action.kind == DecisionKind::terminal
                   ? SearchStatus::terminal
                   : SearchStatus::complete;
    r.completed_depth =
        r.status == SearchStatus::terminal ? 0 : options.nominal_depth;
    r.decision = line.action.expand();
    r.score = line.score;
    r.principal_variation = line.pv.expand();
    r.pv_end = line.end;
    r.pv_intended_move = std::move(line.intended);
  } catch (const EvaluationError &ex) {
    r.status = SearchStatus::evaluator_failed;
    r.diagnostic = ex.what();
  } catch (const std::exception &ex) {
    r.status = SearchStatus::search_error;
    r.diagnostic = ex.what();
  } catch (...) {
    r.status = SearchStatus::search_error;
    r.diagnostic = "unknown traversal exception";
  }
  if (r.status == SearchStatus::search_error ||
      r.status == SearchStatus::evaluator_failed) {
    r.decision.reset();
    r.score.reset();
    r.principal_variation.clear();
    r.pv_end.reset();
    r.pv_intended_move.clear();
    r.completed_depth = 0;
  }
  r.statistics.elapsed = std::chrono::steady_clock::now() - start;
  return r;
}
IterativeSearchResult iterative_search(
    const ChessCore &c, const Position &root, const GameHistory &h, Evaluator &e,
    IterativeSearchOptions options, CancellationToken cancellation,
    SearchProgress progress, TranspositionTableUse table_use) {
  const auto start = std::chrono::steady_clock::now();
  IterativeSearchResult r;
  r.provenance.options = options;
  r.provenance.history_incomplete = !h.complete();
  std::optional<ChessDecision> fallback;
  auto elapsed = [&] {
    r.statistics.elapsed = std::chrono::steady_clock::now() - start;
  };
  try {
    r.provenance.evaluator_identity = e.identity();
    if (options.max_depth && (*options.max_depth < 1 || *options.max_depth > 64))
      throw std::invalid_argument("max depth must be in [1,64]");
    if (options.multipv_count < 1 || options.multipv_count > 256)
      throw std::invalid_argument("MultiPV count must be in [1,256]");
    if (!h.matches_root(c, root))
      throw std::invalid_argument("history/root mismatch");
    r.provenance.root = evaluation_snapshot(*c.snapshot(root));
    r.provenance.history = h.occurrences();
    if (!e.usable())
      throw EvaluationError("evaluator is quarantined");
    // Separate heuristic score namespace in the experimental UCI policy range.
    // Fixed-depth API and exact MultiPV paths are unchanged. Do not consume a
    // caller's already reserved high-bit policy in the experiment.
    const auto s31_policy_bit = std::uint64_t{1} << 63;
    const auto s31_qid = q_pruning_policy(e.identity()).id;
    // R1b production default: qualify only the accepted E3 identity for B.
    // Unknown evaluator QS policy remains unchanged; identity is not a security boundary.
    const auto &r1b_id=e.identity();
    const char *r1b_flag=std::getenv("CELAB_R1B_NNUE_LMR");
    const bool r1b_nnue = (!r1b_flag || (r1b_flag[0]=='1' && r1b_flag[1]=='\0')) &&
        s31_qid==0 && r1b_id.module_id=="org.chesslab.experimental.e3.nnueprobe" &&
        r1b_id.module_version=="1.0.0" && r1b_id.canonical_configuration=="{}" &&
        r1b_id.abi_major==2 && r1b_id.abi_minor==0 &&
        r1b_id.snapshot_major==1 && r1b_id.snapshot_minor==0 &&
        s32_enabled() && table_use.value_policy <= 2147483647ULL;
    // R2.5: qualify L-PST dynamic LMR separately from quiet history.
    // Require the exact built incremental provider, not only shared QS ID 18.
    const bool r25_lpst_id = s31_qid==18 &&
        r1b_id.module_id=="org.chesslab.experimental.r8strength.h53-n05-q10-k20" &&
        r1b_id.module_version=="1.0.0" && r1b_id.canonical_configuration=="{}" &&
        r1b_id.abi_major==2 && r1b_id.abi_minor==0 &&
        r1b_id.snapshot_major==1 && r1b_id.snapshot_minor==0;
    const char *r25_flag=std::getenv("CELAB_R25_LPST_LMR");
    const bool r25_lpst = r25_lpst_id && (!r25_flag || (r25_flag[0]=='1' && r25_flag[1]=='\0')) &&
        detail::incremental_evaluator_kind(e)==6 && s32_enabled() &&
        table_use.value_policy <= 2147483647ULL;
    const bool s31_enable = s31_lmr_enabled() && s11_quiescence_enabled() && options.alpha_beta_enabled &&
        options.multipv_count==1 && options.single_pv_play_only &&
        native_chess_core(c) && (s31_qid==17 || (s31_qid==18 && r1b_id.module_id=="org.chesslab.experimental.e1.materialpst") || r1b_nnue || r25_lpst) &&
        !(table_use.value_policy & s31_policy_bit);
    // Dynamic mode is restricted to the public UCI policy-number range.
    // Separate its numeric TT entries from both baseline and accepted S3.1.
    const bool s32_dynamic = s31_enable && s32_enabled() && table_use.value_policy <= 2147483647ULL;
    const char *s41_flag=std::getenv("CELAB_S41");
    // R2.6: qualify only single-move history for the exact L-PST fast path.
    const char *r26_flag=std::getenv("CELAB_R26_LPST_HISTORY");
    const bool r26_lpst_history=r25_lpst && (!r26_flag || (r26_flag[0]=='1' && r26_flag[1]=='\0'));
    const bool s41_enable=(!r25_lpst_id || r26_lpst_history) && s32_dynamic && (!s41_flag || (s41_flag[0]=='1' && s41_flag[1]=='\0'));
    // Dynamic LMR eligibility already requires the caller's low 31-bit policy.
    if(s41_enable)table_use.value_policy |= (std::uint64_t{1}<<60) | (std::uint64_t{1}<<57); // S4.2b.1 distinct history namespace

    if (s31_enable) table_use.value_policy |= s31_policy_bit;
    if (s32_dynamic) table_use.value_policy |= (std::uint64_t{1} << 62) | (std::uint64_t{1} << 61);
    if(std::getenv("CELAB_S41_POLICY_TRACE"))
      std::fprintf(stderr,"CELAB_S41_POLICY enabled=%d tt_policy=%llu\n",int(s41_enable),
        static_cast<unsigned long long>(table_use.value_policy));
    std::optional<detail::TTSession> session;
    if (options.alpha_beta_enabled && table_use.table) {
      session.emplace(table_use, e.identity().fingerprint, h.complete(),
                      r.statistics.transposition, cancellation);
      if (!session->enabled()) session.reset();
    }
    r.provenance.tt_numeric_certified = session &&
        table_use.evaluator != EvaluatorCacheCompatibility::not_certified;
    r.provenance.tt_value_policy = table_use.value_policy;
    if (std::getenv("CELAB_R1B_POLICY_TRACE"))
      std::fprintf(stderr,"CELAB_R1B_POLICY qid=%u nnue=%d lmr=%d dynamic=%d tt_policy=%llu numeric=%d\n",
          s31_qid,int(r1b_nnue),int(s31_enable),int(s32_dynamic),
          static_cast<unsigned long long>(table_use.value_policy),int(r.provenance.tt_numeric_certified));
    // Compile-time selection changes only the representation. Normal callers need
    // no experimental activation scope; each iterative invocation owns its tree.
#if defined(CHESS_LAB_ORDERING_NONE)
    detail::OrderingTree ordering(nullptr);
#else
    const detail::OrderingControl defaults{detail::production_ordering_config, nullptr};
    detail::OrderingTree ordering(detail::ordering_control ? detail::ordering_control : &defaults);
#endif
    auto p = c.clone(root);
    Traversal t{c, *p, e, {1, options.alpha_beta_enabled}, r.statistics,
                h.occurrences()};
    t.s31_enabled = s31_enable;
    t.s32_dynamic = s32_dynamic;
    if(s41_enable)t.s41=std::make_unique<S41History>();
    t.s41_trace=std::getenv("CELAB_S41_TRACE")!=nullptr;
    const bool activation_trace=std::getenv("CELAB_ACTIVATION_TRACE")!=nullptr;
    if(activation_trace) {
#ifdef CELAB_IE4_CERTIFIED_SHA
      const int ie4_active=int(t.ie4.active());
#else
      const int ie4_active=0;
#endif
      std::fprintf(stderr,"CELAB_ACTIVATION qs=%d mode=%u ie4=%d\n",
          int(s11_quiescence_enabled()),t.ie.mode,ie4_active);
    }

    if(std::getenv("CELAB_E1_QPOLICY_TRACE"))
      std::fprintf(stderr,"CELAB_E1_QPOLICY id=%u see=%d cutoff=%d delta=%d margin=%d\n",
          t.q_policy.id,int(t.q_policy.see_enabled),t.q_policy.see_cutoff_cp,
          int(t.q_policy.delta_enabled),t.q_policy.delta_margin_cp);
    if (ordering.enabled()) t.ordering = &ordering;
#if defined(CHESS_LAB_ORDERING_B2)
    t.ordering_maintenance = detail::ordering_control && detail::ordering_control->config.time_maintenance;
#endif
    // Validation/terminal detection and safe fallback enumeration precede
    // attaching the observer: a cancelled terminal never becomes a fallback.
    auto root_prepared = prepare_node(c, *p);
    const auto &snapshot = root_prepared.snapshot;
    if (auto line = t.terminal(0, root_prepared)) {
      ++r.statistics.visited_nodes;
      r.status = IterativeSearchStatus::terminal;
      r.terminal_decision = line->action.expand();
      r.terminal_score = line->score;
    } else {
      auto &legal = root_prepared.legal;
      if (legal.empty())
        throw std::runtime_error("ongoing root has no legal moves");
      fallback = ChessDecision{DecisionKind::play, legal.front().text.str()};
      t.cancellation = std::move(cancellation);
      t.poll();
      if (session) {
        session->start(h.occurrences());
        t.cache = &*session;
      }
      auto variation = [](Line line) {
        return SearchVariation{line.action.expand(), line.score,
             line.pv.expand(), line.end, std::move(line.intended)};
      };
      for (int depth = 1; depth <= options.max_depth.value_or(64); ++depth) {
        t.poll();
        if (t.ordering) t.ordering->begin();
        t.options.nominal_depth = depth;
        t.s41_counts={};
        if constexpr (s31_diagnostics) {
          t.s31_max_ply=0; t.s31_attempted=0; t.s31_researched=0;
          t.s31_accepted=0; t.s31_check_protected=0;
          t.s32_attempted.fill(0); t.s32_researched.fill(0);
        }
        t.previous = options.previous_pv_ordering_enabled && r.completed
                         ? &*r.completed : nullptr;
        std::vector<SearchVariation> ranking;
        if (options.multipv_count == 1 && options.single_pv_play_only) {
          // Reuse exact traversal/tie refinement, sharing the incumbent window
          // across root candidates. Never probe/store this root: its optional
          // claim policy differs from ordinary (including cached) descendants.
          ranking.push_back(variation(t.node(depth, 0, root_prepared, {}, {}, true, true)));
        } else {
        ++r.statistics.visited_nodes; // legacy independent exact root ranking
        t.moves(root_prepared, false); // canonical intended claim order
        t.annotate_claims(root_prepared);
        if (auto claim = t.claim(root_prepared))
          ranking.push_back(variation(std::move(*claim)));
        auto &root_moves=t.moves(root_prepared, true);
        for (auto &m : root_moves) {
          t.poll();
          // Independent full-window search: every candidate is exact. The
          // shared traversal refines internal ordering ties before publishing.
          auto line = t.child(root_prepared, m, [&](PreparedNode &next) {
            return t.node(depth - 1, 1, next, {}, {}, true);
          }, depth == 1 ? (s11_quiescence_enabled() ? (s17a_lazy() ? PreparationPurpose::search_horizon : PreparationPurpose::eager) : PreparationPurpose::search_horizon) : PreparationPurpose::search_inner);
          if (t.ordering) {
            const bool improving = std::all_of(ranking.begin(),ranking.end(),[&](const auto &v){
              return snapshot->side_to_move()==Side::white?line.score>v.score:line.score<v.score;});
            t.ordering->observe(t.ordering_node,m.text,improving?3:2,ranking.size()+1);
          }
          line.action = {DecisionKind::play, m.text};
          line.pv.prepend(m.text);
          ranking.push_back(variation(std::move(line)));
        }
        }
        if (t.ordering) t.ordering->seal(t.ordering_node);
        bool white = snapshot->side_to_move() == Side::white;
        std::sort(ranking.begin(), ranking.end(), [&](const auto &a, const auto &b) {
          if (a.score != b.score)
            return white ? a.score > b.score : a.score < b.score;
          return canonical_before(a.decision, b.decision);
        });
        ranking.erase(ranking.begin() + std::min(options.multipv_count, ranking.size()),
                      ranking.end());
        if (t.history != h.occurrences() || !t.path.empty())
          throw std::runtime_error("unbalanced search history/path");
        elapsed();
        CompletedDepth next{depth, ranking.front(), std::move(ranking),
                            r.statistics, r.provenance};
        // Linearization point: last observation before moving the complete
        // detached snapshot into committed storage. A later request retains it.
        t.poll();
        t.previous = nullptr;
        if (t.ordering) t.ordering->commit();
        r.completed = std::move(next);
#ifdef CELAB_IE4_CERTIFIED_SHA
        if(activation_trace && t.ie4.active())
          std::fprintf(stderr,"CELAB_ACTIVATION_IE4 depth=%d ready=%d\n",depth,int(t.ie4.direct_ready()));
#endif
        if(t.s41_trace) {
          std::fprintf(stderr,"CELAB_S41 depth=%d nodes=%llu eligible=%llu scans=%llu examined=%llu positive=%llu rotated=%llu rewards=%llu cutoffs=%llu first_cutoffs=%llu picked_first_cutoffs=%llu penalty_attempts=%llu penalty_changes=%llu\n",depth,
            static_cast<unsigned long long>(t.s41_counts.nodes),
            static_cast<unsigned long long>(t.s41_counts.eligible),
            static_cast<unsigned long long>(t.s41_counts.scans),
            static_cast<unsigned long long>(t.s41_counts.examined),
            static_cast<unsigned long long>(t.s41_counts.positive),
            static_cast<unsigned long long>(t.s41_counts.rotated),
            static_cast<unsigned long long>(t.s41_counts.rewards),
            static_cast<unsigned long long>(t.s41_counts.cutoffs),
            static_cast<unsigned long long>(t.s41_counts.first_cutoffs),
            static_cast<unsigned long long>(t.s41_counts.picked_first_cutoffs),
            static_cast<unsigned long long>(t.s41_counts.penalty_attempts),
            static_cast<unsigned long long>(t.s41_counts.penalty_changes));
          std::fflush(stderr);
        }
        if constexpr (s31_diagnostics) {
          std::fprintf(stderr,"CELAB_S30 depth=%d max_visited_ply=%llu\n",depth,
              static_cast<unsigned long long>(t.s31_max_ply));
          std::fprintf(stderr,"CELAB_S31 depth=%d reductions=%llu researches=%llu accepted=%llu checks_protected=%llu\n",depth,
              static_cast<unsigned long long>(t.s31_attempted),
              static_cast<unsigned long long>(t.s31_researched),
              static_cast<unsigned long long>(t.s31_accepted),
              static_cast<unsigned long long>(t.s31_check_protected));
          std::fprintf(stderr,"CELAB_S32 depth=%d r1=%llu r2=%llu r3=%llu retry1=%llu retry2=%llu retry3=%llu\n",depth,
              static_cast<unsigned long long>(t.s32_attempted[1]),
              static_cast<unsigned long long>(t.s32_attempted[2]),
              static_cast<unsigned long long>(t.s32_attempted[3]),
              static_cast<unsigned long long>(t.s32_researched[1]),
              static_cast<unsigned long long>(t.s32_researched[2]),
              static_cast<unsigned long long>(t.s32_researched[3]));
          std::fflush(stderr);
        }
        if (s11_trace_enabled()) {
          std::fprintf(stderr,"CELAB_S11_DEPTH depth=%d mode=%d see=%d prune=%u total=%llu q=%llu see_calls=%llu see_ns=%llu sorted=%llu searched=%llu captures=%llu promotions=%llu ep=%llu evasions=%llu standpat_cut=%llu q_cut=%llu emergency=%llu negative=%llu zero=%llu positive=%llu s12_candidates=%llu s12_pruned=%llu s12_check_protected=%llu s15_zero_pruned=%llu s15_check_pruned=%llu s15_ep_pruned=%llu s15_see_recaptures=%llu s16_delta_tested=%llu s16_delta_pruned=%llu s16_delta_check_protected=%llu s16_positive_pruned=%llu s16_top_pruned=%llu s16_positive_check_protected=%llu\n",
            depth,int(s11_quiescence_enabled()),int(s11_see_order_enabled()),
            unsigned(s11_quiescence_enabled() ? t.q_policy.id : 0U),
            static_cast<unsigned long long>(r.statistics.visited_nodes),
            static_cast<unsigned long long>(t.s11_qnodes),
            static_cast<unsigned long long>(t.s11_see_calls),
            static_cast<unsigned long long>(t.s11_see_ns),
            static_cast<unsigned long long>(t.s11_sorted_nodes),
            static_cast<unsigned long long>(t.s11_searched),
            static_cast<unsigned long long>(t.s11_captures),
            static_cast<unsigned long long>(t.s11_promotions),
            static_cast<unsigned long long>(t.s11_ep),
            static_cast<unsigned long long>(t.s11_evasions),
            static_cast<unsigned long long>(t.s11_standpat_cutoffs),
            static_cast<unsigned long long>(t.s11_search_cutoffs),
            static_cast<unsigned long long>(t.s11_emergency),
            static_cast<unsigned long long>(t.s11_see_negative),
            static_cast<unsigned long long>(t.s11_see_zero),
            static_cast<unsigned long long>(t.s11_see_positive),
            static_cast<unsigned long long>(t.s12_candidates),
            static_cast<unsigned long long>(t.s12_pruned),
            static_cast<unsigned long long>(t.s12_check_protected),
            static_cast<unsigned long long>(t.s15_zero_pruned),
            static_cast<unsigned long long>(t.s15_check_pruned),
            static_cast<unsigned long long>(t.s15_ep_pruned),
            static_cast<unsigned long long>(t.s15_see_recaptures),
            static_cast<unsigned long long>(t.s16_delta_tested),
            static_cast<unsigned long long>(t.s16_delta_pruned),
            static_cast<unsigned long long>(t.s16_delta_check_protected),
            static_cast<unsigned long long>(t.s16_positive_pruned),
            static_cast<unsigned long long>(t.s16_top_pruned),
            static_cast<unsigned long long>(t.s16_positive_check_protected));
          if(s17a_trace())std::fprintf(stderr,
            "CELAB_S17A_DEPTH depth=%d mode=%u stage5=%llu expansions=%llu fallback=%llu generated=%llu quiet_promos_generated=%llu capture_promos_generated=%llu quiet_promos_eligible=%llu capture_promos_eligible=%llu quiet_promos_searched=%llu capture_promos_searched=%llu quiet_promos_excluded=%llu\n",
            depth,s17a_mode(),
            static_cast<unsigned long long>(t.s17a_stage5),
            static_cast<unsigned long long>(t.s17a_lazy_expansions),
            static_cast<unsigned long long>(t.s17a_claim_fallbacks),
            static_cast<unsigned long long>(t.s17a_generated),
            static_cast<unsigned long long>(t.s17a_quiet_promo_generated),
            static_cast<unsigned long long>(t.s17a_capture_promo_generated),
            static_cast<unsigned long long>(t.s17a_quiet_promo_eligible),
            static_cast<unsigned long long>(t.s17a_capture_promo_eligible),
            static_cast<unsigned long long>(t.s17a_quiet_promo_searched),
            static_cast<unsigned long long>(t.s17a_capture_promo_searched),
            static_cast<unsigned long long>(t.s17a_excluded_quiet_promo));
          std::fprintf(stderr,"CELAB_S11_HIST depth=%d qply=",depth);
          for(std::size_t q=0;q<t.s11_qhist.size();++q)
            std::fprintf(stderr,"%s%llu",q?",":"",
              static_cast<unsigned long long>(t.s11_qhist[q]));
          std::fprintf(stderr,"\n");
        }
        if (progress) {
          try {
            progress(*r.completed); // value-copy: no alias to engine state
          } catch (const std::exception &ex) {
            throw std::runtime_error(std::string("progress callback: ") + ex.what());
          } catch (...) {
            throw std::runtime_error("unknown progress callback exception");
          }
        }
        t.poll(); // includes requests made by the just-completed callback
        r.status = options.max_depth ? IterativeSearchStatus::depth_reached
                                    : IterativeSearchStatus::depth_limit_reached;
      }
    }
  // Traversal and TT intern/probe polls must share this cancellation boundary.
  } catch (const detail::SearchCancelled &) {
    r.status = IterativeSearchStatus::cancelled;
    if (!r.completed)
      r.unevaluated_fallback = std::move(fallback);
  } catch (const EvaluationError &ex) {
    r.status = IterativeSearchStatus::evaluator_failed;
    r.diagnostic = ex.what();
  } catch (const std::exception &ex) {
    r.status = IterativeSearchStatus::search_error;
    r.diagnostic = ex.what();
  } catch (...) {
    r.status = IterativeSearchStatus::search_error;
    r.diagnostic = "unknown iterative search exception";
  }
  if (r.status == IterativeSearchStatus::evaluator_failed ||
      r.status == IterativeSearchStatus::search_error) {
    r.completed.reset();
    r.unevaluated_fallback.reset();
    r.terminal_decision.reset();
    r.terminal_score.reset();
  }
  elapsed();
  return r;
}
// Benchmark-only instrumentation accessors (not part of public chess API).
extern "C" int celab_t13a_config() noexcept { return t13a_mode(); }
extern "C" void celab_t13a_reset() noexcept { t13a_counts={}; }
extern "C" void celab_t13a_dump() noexcept {
  std::fprintf(stderr,"CELAB_T13A_COUNTS mode=%d lazy_prepared=%llu lazy_expanded=%llu early_probes=%llu early_exact_returns=%llu early_bound_returns=%llu early_nonreturns=%llu deferred_order_nodes=%llu order_skipped_returns=%llu\n",
    t13a_mode(),static_cast<unsigned long long>(t13a_counts.lazy_prepared),
    static_cast<unsigned long long>(t13a_counts.lazy_expanded),
    static_cast<unsigned long long>(t13a_counts.early_probes),
    static_cast<unsigned long long>(t13a_counts.early_exact_returns),
    static_cast<unsigned long long>(t13a_counts.early_bound_returns),
    static_cast<unsigned long long>(t13a_counts.early_nonreturns),
    static_cast<unsigned long long>(t13a_counts.deferred_order_nodes),
    static_cast<unsigned long long>(t13a_counts.order_skipped_returns));
}
} // namespace chess_lab
