#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numeric>
#include <vector>
#include <png.h>

struct V {
    double x{}, y{}, z{};
    V operator+(V b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(V b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(double b) const { return {x*b,y*b,z*b}; }
    V operator/(double b) const { return *this*(1/b); }
    double operator[](int axis) const { return axis==0 ? x : axis==1 ? y : z; }
};
V multiply(V a,V b) { return {a.x*b.x,a.y*b.y,a.z*b.z}; }
double dot(V a,V b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
V cross(V a,V b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
V unit(V a) { return a/std::sqrt(dot(a,a)); }
V minv(V a,V b) { return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)}; }
V maxv(V a,V b) { return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)}; }
double clamp(double v) { return std::clamp(v,0.,1.); }

struct Bounds {
    V lo{1e8,1e8,1e8}, hi{-1e8,-1e8,-1e8};
    void add(Bounds b) { lo=minv(lo,b.lo); hi=maxv(hi,b.hi); }
};
struct Ray {
    V o,d,inv;
    Ray(V from,V direction):o(from),d(direction) {
        auto reciprocal=[](double v){ return std::abs(v)<1e-12 ? std::copysign(1e12,v) : 1/v; };
        inv={reciprocal(d.x),reciprocal(d.y),reciprocal(d.z)};
    }
};
bool slab(Bounds b,const Ray& r,double lim,double& first,double& last) {
    V a=multiply(b.lo-r.o,r.inv), c=multiply(b.hi-r.o,r.inv);
    V near=minv(a,c), far=maxv(a,c);
    first=std::max({near.x,near.y,near.z});
    last=std::min({far.x,far.y,far.z});
    return last>0.025 && first<lim && first<=last;
}

enum M { cream,cap,oak,oakDark,carpet,hall,tile,porcelain,fabric,fabricLight,
         dark,metal,glass,screen,slabSide,ground,hinge, sinkShade, paper, foliage };
const std::array<V,20> colors={{
    {0.88,0.76,0.59},{0.98,0.89,0.73},{0.65,0.42,0.22},{0.49,0.30,0.15},
    {0.47,0.39,0.30},{0.56,0.46,0.35},{0.58,0.54,0.46},{0.92,0.92,0.85},
    {0.58,0.49,0.36},{0.83,0.73,0.56},{0.12,0.102,0.080},{0.40,0.39,0.32},
    {0.49,0.62,0.62},{0.14,0.17,0.17},{0.46,0.36,0.27},{0.73,0.67,0.59},
    {0.65,0.45,0.21},{0.48,0.58,0.58},{0.86,0.84,0.75},{0.24,0.32,0.18}
}};
struct Obj { Bounds b; M material; bool ellipse; double bevel; };
struct Node { Bounds b; int left=-1,right=-1,start=0,end=0; };
std::vector<Obj> objects;
std::vector<int> order;
std::vector<Node> nodes;
void box(double x0,double y0,double z0,double x1,double y1,double z1,M m,double bevel=.8) {
    objects.push_back({{{x0,y0,z0},{x1,y1,z1}},m,false,bevel});
}
void ell(double x,double y,double z,double dx,double dy,double dz,M m) {
    objects.push_back({{{x-dx,y-dy,z-dz},{x+dx,y+dy,z+dz}},m,true,0});
}
int build(int from,int to) {
    Bounds b;
    for(int i=from;i<to;++i) b.add(objects[order[i]].b);
    int id=static_cast<int>(nodes.size());
    nodes.push_back({b,-1,-1,from,to});
    if(to-from<=5) return id;
    V span=b.hi-b.lo;
    int axis=span.y>span.x ? 1 : 0;
    if(span.z>span[axis]) axis=2;
    int mid=(from+to)/2;
    std::nth_element(order.begin()+from,order.begin()+mid,order.begin()+to,[axis](int a,int c){
        return (objects[a].b.lo+objects[a].b.hi)[axis]<(objects[c].b.lo+objects[c].b.hi)[axis];
    });
    int left=build(from,mid),right=build(mid,to);
    nodes[id].left=left;
    nodes[id].right=right;
    return id;
}
struct Hit { double t; int id=-1; V normal{}; };
bool hit_object(int id,const Ray& ray,Hit& h,bool shadow,bool skip_glass) {
    const Obj& obj=objects[id];
    if((shadow||skip_glass)&&obj.material==glass) return false;
    double a,b;
    if(!slab(obj.b,ray,h.t,a,b)) return false;
    V center=(obj.b.hi+obj.b.lo)*.5, half=(obj.b.hi-obj.b.lo)*.5;
    if(obj.ellipse) {
        V inv{1/half.x,1/half.y,1/half.z};
        V s=multiply(ray.o-center,inv), d=multiply(ray.d,inv);
        double aa=dot(d,d), bb=dot(s,d), cc=dot(s,s)-1;
        double disc=bb*bb-aa*cc;
        if(disc<0) return false;
        a=(-bb-std::sqrt(disc))/aa;
        if(a<.027) a=(-bb+std::sqrt(disc))/aa;
        if(a<.027||a>=h.t) return false;
        h={a,id,shadow ? V{} : unit(multiply(s+d*a,inv))};
        return true;
    }
    if(a<.027) a=b;
    if(a<.027||a>=h.t) return false;
    V n{};
    if(!shadow) {
        double bevel=std::min({obj.bevel,half.x*.8,half.y*.8,half.z*.8});
        V v=ray.o+ray.d*a-center, size=half-V{bevel,bevel,bevel};
        n=unit(v-V{std::clamp(v.x,-size.x,size.x),std::clamp(v.y,-size.y,size.y),std::clamp(v.z,-size.z,size.z)});
    }
    h={a,id,n};
    return true;
}
bool trace(int root,const Ray& ray,Hit& h,bool shadow=false,bool skip_glass=false) {
    double a,b;
    const auto& n=nodes[root];
    if(!slab(n.b,ray,h.t,a,b)) return false;
    if(n.left<0) {
        bool found=false;
        for(int i=n.start;i<n.end;++i) {
            if(hit_object(order[i],ray,h,shadow,skip_glass)) {
                if(shadow) return true;
                found=true;
            }
        }
        return found;
    }
    bool left=trace(n.left,ray,h,shadow,skip_glass);
    if(left&&shadow) return true;
    bool right=trace(n.right,ray,h,shadow,skip_glass);
    return left||right;
}

void wx(double x0,double x1,double y,double thick,double height) {
    if(x0>=x1) return;
    box(x0,y-thick*.5,0,x1,y+thick*.5,height-1.4,cream);
    box(x0,y-thick*.5,height-1.4,x1,y+thick*.5,height,cap,.32);
}
void wy(double y0,double y1,double x,double thick,double height) {
    if(y0>=y1) return;
    box(x-thick*.5,y0,0,x+thick*.5,y1,height-1.4,cream);
    box(x-thick*.5,y0,height-1.4,x+thick*.5,y1,height,cap,.32);
}
void window(double a,double b,double side,bool alongx) {
    auto prism=[=](double u,double v,double low,double top,double thickness,M m) {
        if(alongx) box(u,side-thickness*.5,low,v,side+thickness*.5,top,m);
        else box(side-thickness*.5,u,low,side+thickness*.5,v,top,m);
    };
    prism(a,b,0,26,14,cream);
    prism(a-1,b+1,25,28,16,cap);
    prism(a,b,80,87,14,cream);
    prism(a,b,28,30,4,metal);
    prism(a,b,77,80,4,metal);
    prism(a,b,30,77,1.3,glass);
    for(int i=0;i<=3;++i) {
        double at=a+(b-a)*i/3;
        prism(at-1.2,at+1.2,28,80,4,metal);
    }
}
void openDoor(double hingeX,double hingeY,double width,bool alongx,int direction) {
    double stopX=hingeX+(alongx ? direction*width : 0);
    double stopY=hingeY+(alongx ? 0 : direction*width);
    if(alongx) {
        box(std::min(hingeX,stopX),hingeY-1.55,0.8,std::max(hingeX,stopX),hingeY+1.55,47,oak,1);
        box(stopX-1.2,hingeY-3.2,23,stopX+1.2,hingeY+3.2,25,hinge);
    } else {
        box(hingeX-1.55,std::min(hingeY,stopY),0.8,hingeX+1.55,std::max(hingeY,stopY),47,oak,1);
        box(hingeX-3.2,stopY-1.2,23,hingeX+3.2,stopY+1.2,25,hinge);
    }
}
void seamx(double x0,double x1,double y) { box(x0,y-1.2,.015,x1,y+1.2,.21,metal,.07); }
void seamy(double y0,double y1,double x) { box(x-1.2,y0,.015,x+1.2,y1,.21,metal,.07); }
void chair(double x,double y,int orientation,bool task=false) {
    const double c[]={1,0,-1,0},s[]={0,1,0,-1};
    auto shape=[&](double u,double v,double z,double p,double q,double h,M mat,double bevel) {
        V a{x+c[orientation]*u-s[orientation]*v,y+s[orientation]*u+c[orientation]*v,z};
        V b{x+c[orientation]*p-s[orientation]*q,y+s[orientation]*p+c[orientation]*q,h};
        V l=minv(a,b),t=maxv(a,b);
        box(l.x,l.y,l.z,t.x,t.y,t.z,mat,bevel);
    };
    double w=task?10.5:10;
    for(double i:{-7.,7.}) for(double j:{-7.,7.}) shape(i-1,j-1,.2,i+1,j+1,15,task?dark:oakDark,.4);
    shape(-w,-8.8,14,w,8.8,19,task?fabric:fabricLight,2.3);
    shape(-w,-9,18,w,-5,33,task?fabric:fabricLight,2.4);
    if(task) {
        shape(-11.9,-4,18,-10,6,24,dark,.7);
        shape(10,-4,18,11.9,6,24,dark,.7);
    }
}
void tabletop(double x0,double y0,double x1,double y1,double z=34) {
    for(double x:{x0+6,x1-6}) for(double y:{y0+6,y1-6})
        box(x-2,y-2,.1,x+2,y+2,z,oakDark);
    box(x0,y0,z,x1,y1,z+3.6,oak,1.55);
}
void cabinet(double x0,double y0,double x1,double y1,int count,double z=37,bool frontNorth=true) {
    box(x0,y0,2,x1,y1,z-2,oakDark,1);
    double width=(x1-x0)/count;
    for(int i=0;i<count;++i) {
        double x=x0+width*i, yf=frontNorth?y0:y1;
        box(x+.55,yf-1.1,5,x+width-.55,yf+1.1,z-2,oak,1);
        box(x+width*.37,yf-2.15,z-10,x+width*.63,yf+1.65,z-9,hinge,.3);
    }
    box(x0-.35,y0-.35,z-2,x1+.35,y1+.35,z+.2,oak,1.25);
}
void basin(double x,double y,double z,double sx=13,double sy=7) {
    ell(x,y,z,sx+1.5,sy+1.5,2.35,porcelain);
    ell(x,y,z+1.15,sx*.81,sy*.79,1.5,sinkShade);
    ell(x,y,z+1.61,sx*.66,sy*.66,1.16,porcelain);
    box(x-.85,y-sy-2,z,x+.85,y-sy, z+7,metal,.6);
    box(x-.85,y-sy-1,z+6,x+.85,y-sy+4,z+7.4,metal,.55);
}
void wc(double x,double y) {
    box(x-10,y-9,.4,x+10,y+4,22,porcelain,2.6);
    box(x-11,y-11,20,x+11,y-1,35,porcelain,2.1);
    ell(x,y+9,13,9.6,13.5,11,porcelain);
    ell(x,y+10,20,8.2,9.3,4.5,porcelain);
    ell(x,y+10,23.6,5.9,6.7,1.2,sinkShade);
}
void meeting(double x0,double y0,double x1,double y1,bool eight) {
    tabletop(x0,y0,x1,y1);
    for(double x:{x0+(x1-x0)*.29,x0+(x1-x0)*.74}) {
        chair(x,y0-11,0);
        chair(x,y1+11,2);
    }
    for(double y:{y0+(y1-y0)*.30,y0+(y1-y0)*.71}) {
        if(!eight) y=(y0+y1)*.5;
        chair(x0-12,y,3);
        chair(x1+12,y,1);
        if(!eight) break;
    }
    box((x0+x1)*.5-12,(y0+y1)*.5-2,37.6,(x0+x1)*.5+12,(y0+y1)*.5+2,38,dark,.35);
}
void workbench(double x,double y) {
    double e=x+79;
    for(int a=0;a<2;++a) for(int b=0;b<2;++b) {
        double left=x+39.9*a, near=y+53.9*b;
        tabletop(left,near,left+39.1,near+53.1,32);
        double mx=a?left+6:left+33, my=near+23;
        box(mx-2,my-2,35.6,mx+2,my+2,39,metal);
        box(mx-1.2,my-11.4,39,mx+1.2,my+11.4,52.5,screen,1);
        box(mx+(a?6:-9),my-6,35.5,mx+(a?10:-5),my+6,36.2,dark,.2);
    }
    for(double my:{y+28,y+81}) { chair(x-13,my,3,true); chair(e+13,my,1,true); }
    box(x+38.7,y+2,35.5,x+40.8,y+104,47,fabricLight,.7);
}
struct Lamp { double x,y,z,amount,radius; };
#if defined(LIFUD_CHENGDU)
constexpr unsigned reference_width = 1139, reference_height = 766;
constexpr double center_x = 570, center_y = 395, camera_z = 34, camera_width = 1436;
constexpr double vignette_x = 570, vignette_y = 395, vignette_width = 1150, vignette_height = 860;
#include "chengdu_scene.inc"
#else
constexpr unsigned reference_width = 1063, reference_height = 702;
constexpr double center_x = 535, center_y = 356, camera_z = 28, camera_width = 1345;
constexpr double vignette_x = 540, vignette_y = 350, vignette_width = 1080, vignette_height = 800;
std::array<Lamp,14> warm={{
    {138,156,104,.30,100},{210,260,91,.22,52},{321,108,85,.26,45},
    {397,106,88,.26,44},{548,243,110,.22,61},{686,309,112,.22,80},
    {918,143,116,.34,99},{132,498,110,.32,103},{384,519,118,.38,109},
    {554,510,118,.36,112},{716,540,118,.37,105},{950,363,83,.43,54},
    {948,496,81,.34,51},{946,612,89,.26,60}
}};
// Plan coordinates follow the source PNG: x increases rightward and y downward.
// Heights and materials are inferred for the cutaway because the drawing is a plan view.
void create_scene() {
    box(-5000,-5000,-49,5000,5000,-32,ground,.8);
    box(41,25,-32,1029,690,-4,slabSide,2);
    box(41,25,-4,1029,690,0,hall,1.25);
    box(58,42,0,251,281,.35,carpet,.08);
    box(58,293,0,234,674,.35,carpet,.08);
    box(251,375,0,831,674,.35,carpet,.08);
    box(767,42,0,1013,278,.35,carpet,.08);
    box(265,43,0,434,248,.35,tile,.08);
    box(847,302,0,1013,674,.34,tile,.08);

    // Retain the top and left facades and show sill traces along the two cut sides.
    for(auto limits:std::array<std::array<double,2>,5>{{{41,120},{240,320},{413,473},{594,803},{936,1029}}})
        wx(limits[0],limits[1],33,15,87);
    for(auto limits:std::array<std::array<double,2>,4>{{{120,240},{320,413},{473,594},{803,936}}})
        window(limits[0],limits[1],33,true);
    for(auto limits:std::array<std::array<double,2>,4>{{{33,88},{214,361},{455,682},{682,690}}})
        wy(limits[0],limits[1],48,15,87);
    window(88,214,48,false);
    window(361,455,48,false);
    for(auto limits:std::array<std::array<double,2>,5>{{{104,220},{310,426},{447,585},{640,754},{855,963}}}) {
        seamx(limits[0],limits[1],682);
        seamx(limits[0],limits[1],685);
    }
    for(auto limits:std::array<std::array<double,2>,2>{{{89,213},{361,455}}}) {
        seamy(limits[0],limits[1],1020);
        seamy(limits[0],limits[1],1024);
    }

    wy(34,288,258,11,65);
    wx(48,199,288,10,56);
    wy(288,367,181,9,55);
    wx(181,195,367,9,54);
    wy(367,682,245,12,58);
    wx(245,838,367,11,57);
    wy(41,252,356,9,63);
    wx(287,397,250,9,38);
    wy(33,291,444,11,70);
    wy(33,291,621,11,68);
    wx(444,505,290,9,56);
    wx(584,622,290,9,56);
    wy(33,261,632,9,64);
    wy(33,288,760,10,68);
    wx(632,760,123,10,58);
    wx(632,760,260,10,58);
    wx(821,1026,287,11,61);
    wy(287,312,838,10,57);
    wy(356,425,838,10,58);
    wy(470,565,838,10,56);
    wy(608,683,838,10,55);
    wx(838,1022,408,10,54);
    wx(838,1022,539,10,55);
    openDoor(202,286,41,false,-1);
    openDoor(194,369,39,false,1);
    openDoor(277,251,37,false,-1);
    openDoor(427,251,37,false,-1);
    openDoor(817,285,42,false,-1);
    openDoor(840,313,40,true,1);
    openDoor(840,426,40,true,1);
    openDoor(840,565,40,true,1);

    for(int i=0;i<10;++i) {
        double y=69+i*14.85, height=53-i*5.25;
        for(auto x:std::array<std::array<double,2>,2>{{{450,530},{533,614}}}) {
            box(x[0],y,0,x[1],y+14.87,height,oakDark,.45);
            box(x[0],y,height-.95,x[1],y+14.87,height+.28,oak,.28);
        }
    }
    box(530,69,.1,533,218,10,cream,.5);
    box(645,136,.2,747,248,2.6,metal,.6);
    box(648,140,2.6,744,244,3.9,slabSide,.6);
    box(692,141,2.7,694,244,4.5,metal,.3);
    box(694,141,3.8,696,244,4.9,slabSide,.3);

    meeting(100,97,180,195,false);
    cabinet(67,226,199,280,3,34);
    meeting(103,466,191,568,true);
    wc(309,76);
    wc(411,76);
    cabinet(294,218,349,244,1,33);
    cabinet(362,218,417,244,1,33);
    basin(321,230,33,13,6.6);
    basin(391,230,33,13,6.6);
    for(double x:{316.,496.,651.}) workbench(x,484);
    tabletop(850,56,983,104);
    tabletop(849,104,905,158);
    chair(833,127,3,true);
    chair(881,177,2);
    chair(931,173,2);
    box(864,116,37,890,118,53,screen,1);
    box(869,120,37.6,888,127,38.3,dark,.3);
    cabinet(853,225,1010,279,3,36);
    cabinet(869,354,1009,401,3,40);
    box(955,337,40,997,372,52,porcelain,2.4);
    box(961,368,42,994,376,48,dark,.7);
    box(965,370,48,987,383,48.6,paper,.3);
    cabinet(866,500,951,530,2,38);
    cabinet(960,483,1008,531,1,41);
    basin(908,514,38,20,9);
    for(double y:{562.,597.,632.}) cabinet(975,y,1010,y+33,1,36);
}

#endif

std::vector<Lamp> custom_lamps;
bool custom_scene = false;

bool load_scene(const char* path, V& target, double& view_width) {
    FILE* input = std::fopen(path, "r");
    if (!input) return false;
    unsigned count = 0, light_count = 0;
    bool valid = std::fscanf(input, "%lf%lf%lf%lf%u%u", &target.x, &target.y, &target.z,
                             &view_width, &count, &light_count) == 6 &&
                 std::isfinite(view_width) && view_width > 10 && view_width < 4000 &&
                 count > 0 && count <= 7000 && light_count <= 24;
    if (valid) box(-5000,-5000,-45,5000,5000,-27,ground,.8);
    for (unsigned i = 0; valid && i < count; ++i) {
        V low, high;
        unsigned material = 0;
        valid = std::fscanf(input, "%lf%lf%lf%lf%lf%lf%u", &low.x, &low.y, &low.z,
                            &high.x, &high.y, &high.z, &material) == 7 &&
                low.x < high.x && low.y < high.y && low.z < high.z &&
                material < colors.size();
        if (valid) box(low.x, low.y, low.z, high.x, high.y, high.z, static_cast<M>(material));
    }
    for (unsigned i = 0; valid && i < light_count; ++i) {
        Lamp lamp{};
        valid = std::fscanf(input, "%lf%lf%lf%lf%lf", &lamp.x, &lamp.y, &lamp.z,
                            &lamp.amount, &lamp.radius) == 5 && lamp.radius > 0;
        if (valid) custom_lamps.push_back(lamp);
    }
    std::fclose(input);
    return valid;
}

uint32_t step(uint32_t& n) { n^=n<<13; n^=n>>17; n^=n<<5; return n; }
double rng(uint32_t& n) { return (step(n)>>8)*(1./16777216.); }
V model_color(int id,V p,V n,double grain) {
    auto mat=objects[id].material;
    V col=colors[mat];
    if(mat==oak||mat==oakDark) {
        double pattern=.98+.038*std::sin(p.y*1.28+.43*std::sin(p.x*.056)+.09*std::sin(p.x*.24))
            +.016*std::sin(p.y*2.4+.34*std::sin(.031*p.x));
        return col*(pattern+(grain-.5)*.027);
    }
    if(mat==tile && n.z>.7) {
        if(std::fmod(p.x+7,34)<.6 || std::fmod(p.y+2,34)<.6) col=col*.77;
    }
    if(mat==hall && n.z>.7) {
        if(std::fmod(p.x,65)<.5 || std::fmod(p.y,65)<.5) col=col*.89;
    }
    double strength=mat==carpet?.075:mat==fabric?.065:.025;
    return col*(1+(grain-.5)*strength);
}
V shade(const Ray& ray,int root,Hit hit,uint32_t& random,int detail,bool transmission=true) {
    V p=ray.o+ray.d*hit.t,n=hit.normal;
    auto mat=objects[hit.id].material;
    V base=model_color(hit.id,p,n,rng(random));
    double ao=0,direct=0;
    V tangent=unit(cross(std::abs(n.z)>.85?V{0,1,0}:V{0,0,1},n));
    V bitangent=cross(n,tangent);
    int occlusion=detail?8:5, soft=detail?4:2;
    double spin=rng(random)*6.28318530718;
    for(int i=0;i<occlusion;++i) {
        double r=std::sqrt((i+.42)/occlusion),angle=spin+i*2.3999632297;
        V dir=tangent*(r*std::cos(angle))+bitangent*(r*std::sin(angle))+n*std::sqrt(1-r*r);
        Hit occ{mat==ground?180.:88.};
        if(trace(root,Ray(p+n*.18,dir),occ,true)) ao+=1-occ.t/(mat==ground?180.:88.);
    }
    ao/=occlusion;
    for(int i=0;i<soft;++i) {
        V dir=unit(V{-0.47+(rng(random)-.5)*.58,-.40+(rng(random)-.5)*.58,1});
        double incid=dot(n,dir);
        if(incid<=0) continue;
        Hit occ{2000};
        if(!trace(root,Ray(p+n*.19,dir),occ,true)) direct+=incid;
    }
    direct/=soft;
    double feel=.57+.15*std::max(0.,n.z)+.075*std::max(0.,n.x);
    if(mat==ground) feel=.81;
    V color=multiply(base,V{1.0,.99,.97}*(feel*(1-.67*ao))+V{1.0,.96,.88}*(direct*.32));
    if(mat!=ground) {
        const Lamp* lamps = custom_scene ? custom_lamps.data() : warm.data();
        const std::size_t lamp_count = custom_scene ? custom_lamps.size() : warm.size();
        for(std::size_t i=0;i<lamp_count;++i) {
            const auto& lamp = lamps[i];
            V dir=V{lamp.x,lamp.y,lamp.z}-p;
            double dxy=dir.x*dir.x+dir.y*dir.y, rr=lamp.radius*lamp.radius;
            if(dxy>rr*1.6 || dir.z<-5) continue;
            double t=std::sqrt(dot(dir,dir));
            V u=dir/t;
            double facing=dot(n,u);
            if(facing<.02) continue;
            Hit occ{t-.3};
            if(trace(root,Ray(p+n*.14,u),occ,true)) continue;
            double energy=lamp.amount*std::exp(-dxy/rr)*facing*(1-.16*ao);
            color=color+multiply(base,V{1.0,.69,.30})*energy;
        }
    } else {
        double vignette=1-.09*std::min(1.,std::hypot((p.x-vignette_x)/vignette_width,(p.y-vignette_y)/vignette_height));
        color=color*vignette;
    }
    if(mat==glass&&transmission) {
        Hit behind{2500};
        if(trace(root,Ray(p+ray.d*.16,ray.d),behind,false,true)) {
            V through=shade(Ray(p+ray.d*.16,ray.d),root,behind,random,0,false);
            color=through*.58+color*.42+V{.028,.043,.049};
        }
    }
    return color;
}
int decode_png(const char* path) {
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, path)) {
        std::fprintf(stderr, "%s\n", image.message);
        return 2;
    }
    if (image.width != reference_width || image.height != reference_height) {
        std::fprintf(stderr, "Expected a %u × %u reference PNG.\n", reference_width, reference_height);
        png_image_free(&image);
        return 2;
    }
    image.format = PNG_FORMAT_RGBA;
    std::vector<unsigned char> pixels(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr)) {
        std::fprintf(stderr, "%s\n", image.message);
        png_image_free(&image);
        return 2;
    }
    png_image_free(&image);
    return std::fwrite(pixels.data(), 1, pixels.size(), stdout) == pixels.size() ? 0 : 2;
}

int grade_png(const char* input, const char* output, const char* const params[]) {
    const double exposure = std::atof(params[0]), contrast = std::atof(params[1]);
    const double saturation = std::atof(params[2]), warmth = std::atof(params[3]);
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_file(&image, input)) return 2;
    if (image.width != 1840 || image.height != 1250) {
        png_image_free(&image);
        return 2;
    }
    image.format = PNG_FORMAT_RGBA;
    std::vector<unsigned char> pixels(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr)) {
        png_image_free(&image);
        return 2;
    }
    for (std::size_t offset = 0; offset < pixels.size(); offset += 4) {
        V c{pixels[offset]/255., pixels[offset+1]/255., pixels[offset+2]/255.};
        double gray = dot(c, {.2126,.7152,.0722});
        double light = (.5 + (gray-.5)*contrast + exposure - gray);
        c = V{gray,gray,gray} + (c-V{gray,gray,gray})*saturation + V{light+warmth,light,light-warmth};
        for (int i = 0; i < 3; ++i)
            pixels[offset+i] = static_cast<unsigned char>(clamp(c[i])*255+.5);
    }
    return png_image_write_to_file(&image, output, 0, pixels.data(), 0, nullptr) ? 0 : 2;
}

int main(int argc,char** argv) {
    if (argc == 3 && std::strcmp(argv[1], "--decode-reference") == 0) {
        return decode_png(argv[2]);
    }
    if (argc == 8 && std::strcmp(argv[1], "--grade") == 0) {
        return grade_png(argv[2], argv[3], argv+4);
    }
    if(argc<2) return 1;
    const int detail=argc>=3?std::atoi(argv[2]):1;
    const int w=detail?1840:1060,h=detail?1250:700,samples=detail?12:2;
    V target{center_x,center_y,camera_z};
    double view_width = camera_width;
    custom_scene = argc == 4;
    if (custom_scene) {
        if (!load_scene(argv[3], target, view_width)) return 2;
    } else {
        create_scene();
    }
    order.resize(objects.size());
    std::iota(order.begin(),order.end(),0);
    int root=build(0,static_cast<int>(objects.size()));
    // Parallel rays view the plan from its lower-right at a 45° azimuth and 40° elevation.
    const double pitch=40*3.141592653589793/180.;
    const double half=std::sqrt(.5);
    const V camera{std::cos(pitch)*half,std::cos(pitch)*half,std::sin(pitch)};
    const V right{half,-half,0};
    const V up{-std::sin(pitch)*half,-std::sin(pitch)*half,std::cos(pitch)};
    double pixel=view_width/w;
    std::vector<unsigned char> raster(w*h*3);
    #pragma omp parallel for schedule(dynamic,4)
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        V color{};
        uint32_t random=12381U+104729U*x+179425507U*y;
        for(int s=0;s<samples;++s) {
            double xx=x+(s%4+rng(random))/4.-w*.5;
            double yy=h*.5-y-(s/4+rng(random))/std::max(1,samples/4);
            Ray ray(target+right*(xx*pixel)+up*(yy*pixel)+camera*1900,camera*-1);
            Hit hit{4000};
            if(trace(root,ray,hit)) color=color+shade(ray,root,hit,random,detail);
            else color=color+colors[ground]*.8;
        }
        color=color/samples;
        for(int i=0;i<3;++i) {
            double v=clamp(color[i]);
            v=v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055;
            raster[(y*w+x)*3+i]=static_cast<unsigned char>(clamp(v)*255+0.5);
        }
    }
    png_image image{};
    image.version=PNG_IMAGE_VERSION;
    image.format=PNG_FORMAT_RGB;
    image.width=w;
    image.height=h;
    if(!png_image_write_to_file(&image,argv[1],0,raster.data(),0,nullptr)) {
        std::fprintf(stderr,"%s\n",image.message);
        return 2;
    }
}
