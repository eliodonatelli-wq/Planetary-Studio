#pragma once
#include <algorithm>
#include <cmath>
namespace dose {
inline double limit(double x){return std::isfinite(x)?std::clamp(x,0.,3200.):0.;}
// Slider and legacy renderer units are both 32 ticks per percent.
inline double lunar(double v){
    double x=limit(v)/3200.;
    return 3200.*x*(.1+.9*x*x);
}
inline double position(double amount){
    if(amount<=0)return 0;
    if(amount>=3200)return 3200;
    double a=0,b=3200;
    for(int i=0;i<48;++i){double x=(a+b)/2;if(lunar(x)<amount)a=x;else b=x;}
    return (a+b)/2;
}
}
