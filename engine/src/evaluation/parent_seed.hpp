#pragma once
// Reconstruct only piece features of parent from a child and its reversible dirty list.
// Remove all destination pieces before restoring origins (captures/promotions).
inline bool ie4_parent_arrays(const int* pcs,const int* sq,const IE4Dirty& d,int* pp,int* ps) {
  int board[64]{};
  int n=0;
  for(;n<32 && pcs[n];++n){if(sq[n]<0||sq[n]>=64||board[sq[n]])return false;board[sq[n]]=pcs[n];}
  if(pcs[n])return false;
  for(int i=0;i<d.count;++i)if(d.to[i]!=64){if(board[d.to[i]]!=d.pc[i])return false;board[d.to[i]]=0;}
  for(int i=0;i<d.count;++i)if(d.from[i]!=64){if(board[d.from[i]])return false;board[d.from[i]]=d.pc[i];}
  int k=2;bool wk=false,bk=false;
  for(int i=0;i<64;++i){int p=board[i];if(!p)continue;if(p==1){if(wk)return false;wk=true;pp[0]=p;ps[0]=i;}else if(p==7){if(bk)return false;bk=true;pp[1]=p;ps[1]=i;}else{if(k>=32)return false;pp[k]=p;ps[k++]=i;}}
  pp[k]=0;ps[k]=0;return wk&&bk;
}
