#include "lpst_state.hpp"
#include <iostream>
#include <random>
#include <string_view>
using namespace chess_lab;
using namespace chess_lab::detail;
using namespace chess_lab::detail::ie2;
namespace cp=chess_lab::detail::lpst;
using Board=std::array<PieceCode,64>;
static PieceCode pc(unsigned c){return static_cast<PieceCode>(c);}
static int oracle(const Board& b) {
  int base=0,mg=0,eg=0,phase=0;
  for(unsigned sq=0;sq<64;++sq){const unsigned c=static_cast<unsigned>(b[sq]);if(c==12)continue;
    const unsigned k=c%6,o=c<6?sq^56:sq;const int sign=c<6?1:-1;
    if(k<5)base+=sign*material[k];phase+=phase_weight[k];
    mg+=sign*cp::pst[0][k][o];eg+=sign*cp::pst[1][k][o];
  }phase=std::min(24,phase);return base+(phase*mg+(24-phase)*eg)/24;
}
static unsigned count=0;
static void check(const Board& b,NativeBinaryMove m){
    auto after=b;
    unsigned from=m.from(),to=m.uci_to(),moving=static_cast<unsigned>(b[from]);bool white=moving<6;
    after[from]=PieceCode::empty;
    if(m.kind()==NativeBinaryMove::castling){after[m.raw_to()]=PieceCode::empty;after[(from&~7U)|(m.raw_to()>from?5U:3U)]=pc(white?3:9);}
    if(m.kind()==NativeBinaryMove::en_passant)after[white?to-8:to+8]=PieceCode::empty;
    after[to]=m.kind()==NativeBinaryMove::promotion?pc((white?0:6)+m.promotion_index()+1):pc(moving);
    {
        auto old=cp::seed(b),next=cp::advance(old,b,m),ref=cp::seed(after);
        if(!next.equals(ref)||next.score()!=ref.score())throw std::runtime_error("LPST state differential failure");
        if(next.score()!=oracle(after)||old.score()!=oracle(b))throw std::runtime_error("L-PST independent oracle mismatch");
        auto reflected=empty_piece_squares();
        for(unsigned sq=0;sq<64;++sq){unsigned c=static_cast<unsigned>(after[sq]);if(c!=12)reflected[sq^56]=pc((c+6)%12);}
        if(cp::seed(reflected).score()!=-next.score())throw std::runtime_error("LPST color antisymmetry");
    }
    ++count;
}
static NativeBinaryMove move(unsigned f,unsigned t,unsigned kind=0,unsigned promotion=0){return {static_cast<std::uint16_t>((f<<6)|t|kind|(promotion<<12))};}
int main()try{
    Board b=empty_piece_squares();b[4]=pc(5);b[60]=pc(11);
    for(unsigned side=0;side<2;++side){unsigned f=side?60:4;for(unsigned r:{0U,7U}){auto q=b;q[(f&~7U)+r]=pc(side?9:3);check(q,move(f,(f&~7U)+r,NativeBinaryMove::castling));}}
    for(unsigned side=0;side<2;++side){unsigned f=side?28:36,t=side?19:43;auto q=b;q[f]=pc(side?6:0);q[side?t+8:t-8]=pc(side?0:6);check(q,move(f,t,NativeBinaryMove::en_passant));}
    for(unsigned side=0;side<2;++side)for(unsigned kind=0;kind<4;++kind)for(unsigned cap=0;cap<2;++cap){auto q=b;unsigned f=side?9:49,t=side?1:57;q[f]=pc(side?6:0);if(cap){++t;q[t]=pc(side?3:9);}check(q,move(f,t,NativeBinaryMove::promotion,kind));}
    // En passant removing a blocker, and two doubled passed pawns on the edge.
    {auto q=b;q[36]=pc(0);q[35]=pc(6);q[26]=pc(0);q[44]=pc(6);q[51]=pc(0);check(q,move(36,43,NativeBinaryMove::en_passant));}
    {auto q=b;q[8]=pc(0);q[16]=pc(0);q[33]=pc(6);q[41]=pc(6);q[57]=pc(3);check(q,move(57,41));q[41]=pc(3);q[57]=PieceCode::empty;check(q,move(41,33));}
    {auto q=b;q[55]=pc(0);q[62]=pc(9);q[46]=pc(0);q[39]=pc(6);for(unsigned k=0;k<4;++k)check(q,move(55,62,NativeBinaryMove::promotion,k));}
    // Exhaust each pawn origin, possible destination and opposing pawn square.
    // Synthetic transitions, including nonlegal moves; real search verifies legal transitions.
    for(unsigned side=0;side<2;++side)for(unsigned f=8;f<56;++f)for(unsigned t=8;t<56;++t){
        if(f==t)continue;
        for(unsigned e=8;e<56;++e){if(e==f)continue;auto q=b;q[f]=pc(side*6);q[e]=pc((1-side)*6);check(q,move(f,t));}
    }
    // Nonpawn captures can free opposing passers; promotion captures and EP also tested above.
    for(unsigned side=0;side<2;++side)for(unsigned t=8;t<56;++t){auto q=b;q[side?56:0]=pc(side*6+3);q[t]=pc((1-side)*6);for(unsigned e=8;e<56;++e)if(e!=t){q[e]=pc(side*6);check(q,move(side?56:0,t));q[e]=PieceCode::empty;}}
    // Random board transitions, including extreme raw phase, independently
    // recomputed from resulting square arrays; not a chess legality test.
    std::mt19937 rng(20261129);for(unsigned i=0;i<20000;++i){
        auto q=b;for(unsigned sq=0;sq<64;++sq)if(sq!=4&&sq!=60){unsigned c=rng()%15;if(c<12&&c%6!=5)q[sq]=pc(c);}
        unsigned f=rng()%64,t=rng()%64;if(f==t||q[f]==PieceCode::empty||q[t]==pc(5)||q[t]==pc(11))continue;
        unsigned mover=static_cast<unsigned>(q[f]),victim=static_cast<unsigned>(q[t]);if(victim<12&&(mover<6)==(victim<6))continue;
        check(q,move(f,t));
    }
    // Raw phase exceeds clamp; capture reduces it to 24, then to 20.
    auto q=b;for(unsigned sq:{8U,9U,10U,11U,12U,13U})q[sq]=pc(4);q[20]=pc(9);q[21]=pc(10); // phase 30
    check(q,move(8,20));q[8]=PieceCode::empty;q[20]=pc(4); // phase 28
    check(q,move(9,21));q[9]=PieceCode::empty;q[21]=pc(4); // phase 24
    q[22]=pc(10);q[10]=PieceCode::empty; // phase remains 24
    check(q,move(11,22)); // phase 20
    if(count<5000)throw std::runtime_error("insufficient test coverage");
    std::cout<<"LPST_STATE_PASS transitions="<<count<<" state_bytes="<<sizeof(cp::State)<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
