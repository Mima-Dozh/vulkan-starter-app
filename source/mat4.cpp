#include "mat4.hpp"
#include <cmath>
#include <stdexcept>

namespace scene {

float radians(float degrees) { return degrees*std::acos(-1.0f)/180; }
float& Mat4::at(int r,int c) { return data[c*4+r]; }
float Mat4::at(int r,int c) const { return data[c*4+r]; }
Mat4 Mat4::identity() { Mat4 m; for(int i=0;i<4;++i)m.at(i,i)=1; return m; }

Mat4 operator*(const Mat4& a,const Mat4& b) {
    Mat4 c;
    for(int r=0;r<4;++r)for(int col=0;col<4;++col)for(int k=0;k<4;++k)c.at(r,col)+=a.at(r,k)*b.at(k,col);
    return c;
}
std::array<float,4> transform(const Mat4& m,std::array<float,4> v) {
    std::array<float,4> r{};
    for(int i=0;i<4;++i)for(int j=0;j<4;++j)r[i]+=m.at(i,j)*v[j];
    return r;
}
Mat4 translation(Vec3 t) {
    auto m=Mat4::identity();
    m.at(0,3)=t.x;
    m.at(1,3)=t.y;
    m.at(2,3)=t.z;
    return m;
}
Mat4 scaling(Vec3 s) {
    auto m=Mat4::identity();
    m.at(0,0)=s.x;
    m.at(1,1)=s.y;
    m.at(2,2)=s.z;
    return m;
}
Mat4 rotation(Vec3 d) {
    float x=radians(d.x),y=radians(d.y),z=radians(d.z);
    auto rx=Mat4::identity(),ry=rx,rz=rx;
    rx.at(1,1)=rx.at(2,2)=std::cos(x); rx.at(1,2)=-std::sin(x); rx.at(2,1)=std::sin(x);
    ry.at(0,0)=ry.at(2,2)=std::cos(y); ry.at(0,2)=std::sin(y); ry.at(2,0)=-std::sin(y);
    rz.at(0,0)=rz.at(1,1)=std::cos(z); rz.at(0,1)=-std::sin(z); rz.at(1,0)=std::sin(z);
    return rz*ry*rx;
}
Mat4 slope_transform(Vec3 degrees) {
    for(float angle : {degrees.x,degrees.y,degrees.z}) {
        if(!std::isfinite(angle) || angle<=0 || angle>=180)
            throw std::invalid_argument("Slope angles must be between 0 and 180 degrees");
    }
    auto x=Mat4::identity(),y=x,z=x;
    // X inclines the Y edge toward X; Y inclines Z toward Y; Z inclines X toward Z.
    if(degrees.x!=90) {
        x.at(0,1)=std::cos(radians(degrees.x));
        x.at(1,1)=std::sin(radians(degrees.x));
    }
    if(degrees.y!=90) {
        y.at(1,2)=std::cos(radians(degrees.y));
        y.at(2,2)=std::sin(radians(degrees.y));
    }
    if(degrees.z!=90) {
        z.at(2,0)=std::cos(radians(degrees.z));
        z.at(0,0)=std::sin(radians(degrees.z));
    }
    return z*y*x; // Apply local inclinations in X, Y, Z order.
}
Mat4 look_at(Vec3 eye,Vec3 target) {
    auto f=normalized(target-eye),s=normalized(cross(f,{0,1,0})),u=cross(s,f);
    auto m=Mat4::identity();
    m.at(0,0)=s.x; m.at(0,1)=s.y; m.at(0,2)=s.z; m.at(0,3)=-dot(s,eye);
    m.at(1,0)=u.x; m.at(1,1)=u.y; m.at(1,2)=u.z; m.at(1,3)=-dot(u,eye);
    m.at(2,0)=-f.x; m.at(2,1)=-f.y; m.at(2,2)=-f.z; m.at(2,3)=dot(f,eye);
    return m;
}
Mat4 perspective(float fov,float aspect,float n,float f) {
    if(fov<=0||fov>=180||aspect<=0||n<=0||f<=n)throw std::invalid_argument("Invalid perspective");
    float cot=1/std::tan(radians(fov)/2);
    Mat4 m;
    m.at(0,0)=cot/aspect; m.at(1,1)=-cot;
    m.at(2,2)=f/(n-f); m.at(2,3)=n*f/(n-f); m.at(3,2)=-1;
    return m; // Vulkan: Y down, depth in [0,1].
}
Mat4 orthographic(float height,float aspect,float n,float f) {
    if(height<=0||aspect<=0||n<=0||f<=n)throw std::invalid_argument("Invalid orthographic projection");
    auto m=Mat4::identity();
    m.at(0,0)=2/(height*aspect); m.at(1,1)=-2/height;
    m.at(2,2)=1/(n-f); m.at(2,3)=n/(n-f); return m;
}


} // namespace scene
