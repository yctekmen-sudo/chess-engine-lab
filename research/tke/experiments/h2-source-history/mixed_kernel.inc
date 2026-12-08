__global__ void final_mixed_mm(const E4* a,const float* w,float* d,int m,int n,int k){
 const int r=blockIdx.y*16+threadIdx.y,c=blockIdx.x*16+threadIdx.x;
 __shared__ float aa[16][16],ww[16][16];float acc=0.f;
 for(int j=0;j<k;j+=16){int ak=j+threadIdx.x,wc=blockIdx.x*16+threadIdx.y;
  aa[threadIdx.y][threadIdx.x]=(r<m&&ak<k)?float(a[r*k+ak]):0.f;
  ww[threadIdx.x][threadIdx.y]=(wc<n&&ak<k)?w[wc*k+ak]:0.f;
  __syncthreads();for(int i=0;i<16;i++)acc=fmaf(aa[threadIdx.y][i],ww[i][threadIdx.x],acc);__syncthreads();
 }if(r<m&&c<n)d[r*n+c]=acc;
}
void final_mixed_control(){
 const int m=19,n=21,k=37;Storage<E4> a(m*k);Buf w(n*k),d(m*n);vector<E4> h(m*k);vector<float> v(n*k),r(m*n);
 for(int i=0;i<m*k;i++)h[i]=E4(float((i*7+i/k)%9-4)*0.25f);
 for(int i=0;i<n*k;i++)v[i]=float((i*3+i/k)%11-5)*0.125f;
 ck(cudaMemcpy(a.p,h.data(),h.size(),cudaMemcpyHostToDevice));ck(cudaMemcpy(w.p,v.data(),v.size()*4,cudaMemcpyHostToDevice));
 final_mixed_mm<<<dim3((n+15)/16,(m+15)/16),dim3(16,16)>>>(a.p,w.p,d.p,m,n,k);launchcheck();ck(cudaMemcpy(r.data(),d.p,r.size()*4,cudaMemcpyDeviceToHost));
 for(int i=0;i<m;i++)for(int j=0;j<n;j++){float ref=0;for(int z=0;z<k;z++)ref+=float(h[i*k+z])*v[j*k+z];require(r[i*n+j]==ref,"head mixed input GEMM control");}
 cout<<"PASS native final mixed-input GEMM control\n";
}
