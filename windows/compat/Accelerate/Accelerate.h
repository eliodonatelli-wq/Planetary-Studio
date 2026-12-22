#pragma once
#include <complex>
// Only the row-major A * B^T case used by the build 9 convolution layers.
enum Order { CblasRowMajor, CblasNoTrans, CblasTrans };
inline void cblas_sgemm(Order,Order,Order,int m,int n,int k,float alpha,const float*a,int lda,
                        const float*b,int ldb,float beta,float*c,int ldc){
    for(int i=0;i<m;i++)for(int j=0;j<n;j++){
        float sum=0;
        for(int p=0;p<k;p++)sum+=a[i*lda+p]*b[j*ldb+p];
        c[i*ldc+j]=alpha*sum+(beta?beta*c[i*ldc+j]:0);
    }
}
using vDSP_Length=int;
using FFTDirection=int;
using FFTSetup=const char*;
constexpr int FFT_FORWARD=-1, FFT_INVERSE=1, kFFTRadix2=2;
inline FFTSetup vDSP_create_fftsetup(int,int){return "radix2";}
inline void vDSP_destroy_fftsetup(FFTSetup){}
struct DSPSplitComplex {float *realp,*imagp;};
inline void vDSP_fft2d_zip(FFTSetup,DSPSplitComplex*z,int,int,int lx,int ly,int dir){
    int w=1<<lx,h=1<<ly;
    std::vector<std::complex<double>> v(std::max(w,h));
    auto line=[&](int start,int step,int n){
        for(int i=0,j=0;i<n;i++){
            int p=start+i*step;
            v[j]={z->realp[p],z->imagp[p]};
            int bit=n/2;
            while(bit && (j&bit)){j^=bit;bit>>=1;}
            j^=bit;
        }
        for(int len=2;len<=n;len*=2){
            auto root=std::polar(1.,dir*6.283185307179586/len);
            for(int i=0;i<n;i+=len){
                std::complex<double> phase=1.;
                for(int j=i;j<i+len/2;j++,phase*=root){
                    auto t=v[j+len/2]*phase;
                    v[j+len/2]=v[j]-t;v[j]+=t;
                }
            }
        }
        for(int i=0;i<n;i++){
            z->realp[start+i*step]=float(v[i].real());
            z->imagp[start+i*step]=float(v[i].imag());
        }
    };
    for(int y=0;y<h;y++)line(y*w,1,w);
    for(int x=0;x<w;x++)line(x,w,h);
}
