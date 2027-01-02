// Standalone, disposable banked road for the zero-stake experiment on supported builds.
// None of these functions creates a Stick, edits an area or rebuilds a game cache.
#pragma once
#include "bank.h"
#include "road_slope.h"
#include "junction.h"
#include "pad_transition.h"
#include "dt_game.h"
#include "grade_profile.h"
#include <atomic>
#include <memory>
#include <cstddef>
#include <cstdio>
#include <string>

namespace trial {

// Machine edge returned by the same accessor used for GradeReadout and HoldOnSticks.
// The game's aligned vectors have four lanes, with the fourth lane unused here.
struct alignas(32) Edge {
    double x, y, z, pad;
    float dx, dy, dz, unused, width;
};
static_assert(offsetof(Edge, dx) == 0x20 && offsetof(Edge, width) == 0x30);

inline bool Valid(const Edge& e) {
    const double norm = e.dx*e.dx + e.dy*e.dy + e.dz*e.dz;
    return std::isfinite(e.x) && std::isfinite(e.y) && std::isfinite(e.z) &&
        norm > 0.98 && norm < 1.02 && e.width > 0.1f && e.width <= 12;
}
namespace blade_midpoint {
struct Vec {
    double x,y,z;
    double Dot(Vec v) const { return x*v.x+y*v.y+z*v.z; }
    Vec Cross(Vec v) const { return {y*v.z-z*v.y,z*v.x-x*v.z,x*v.y-y*v.x}; }
    bool Unit() const { return std::abs(Dot(*this)-1)<.001; }
};
struct Frame {
    Vec origin,across,up,forward;
    bool Orthonormal() const {
        return across.Unit() && up.Unit() && forward.Unit() &&
            std::abs(across.Dot(up))<.001 && std::abs(up.Dot(forward))<.001 &&
            std::abs(forward.Dot(across))<.001 && across.Cross(up).Dot(forward)>.999;
    }
};

// The K11 grade accessor returns the lowest shape contact, including either
// side plate. Sampling another half-width from that point invents a third tip.
// Match the plate in blade-local coordinates before using the cutting line
// measured on the main profile. Do not shift a centred contact or guess from
// the road, the cab heading, or the sign of the roll.
inline bool Resolve(const Frame& f, Edge& edge) {
    const auto& [p,x,y,z]=f;
    if (!f.Orthonormal() || !(x.Dot({edge.dx,edge.dy,edge.dz})>.999 &&
          std::abs(edge.width-7.4)<.001)) return false;
    const Vec delta{edge.x-p.x,edge.y-p.y,edge.z-p.z};
    const double side=std::abs(delta.Dot(x));
    if (side<.005) return true;
    // Plate centre at +/-3.615, bottom at -.703, half-depth .555 about .920 m.
    if (!(std::abs(side-3.615)<.005 && std::abs(delta.Dot(y)+.703)<.005 &&
          std::abs(std::abs(delta.Dot(z)-.920)-.555)<.005)) return false;
    edge.x=p.x-1.0135*y.x+.930*z.x;
    edge.y=p.y-1.0135*y.y+.930*z.y;
    edge.z=p.z-1.0135*y.z+.930*z.z;
    return Valid(edge);
}

// Fixed scripted edge. Check the definition, body index,
// transform stride and columns used by the game's own grade reader.
inline bool Layout() {
    if (dtg::Staging()) {
        return dtg::Is(0x1C2DF1,"4c8b89701d0000450fb691f0110000") &&
            dtg::Is(0x1C2E30,"4180b988110000007466") &&
            dtg::Is(0x1C2EA0,"4d638184110000") && dtg::Is(0x1C2EC6,"e8d5faffff") &&
            dtg::Is(0x1C2A12,"49c1e2084c0392801d0000") &&
            dtg::Is(0x1C2ABD,"c4c17d106260c4410057ffc4c17c5a6a20c4c17c5a5a30c4c17c5a5240");
    }
    return dtg::g_b==&dtg::kPublic &&
        dtg::Is(0x1E1F51,"4c8b89701d0000450fb691d0100000") &&
        dtg::Is(0x1E1F90,"4180b968100000007466") &&
        dtg::Is(0x1E2000,"4d638164100000") && dtg::Is(0x1E2026,"e8d5faffff") &&
        dtg::Is(0x1E1B72,"49c1e2084c0392801d0000") &&
        dtg::Is(0x1E1C1D,"c4c17d106260c4410057ffc4c17c5a6a20c4c17c5a5a30c4c17c5a5240");
}
inline bool ShapeLayout() {
    if (dtg::Staging()) return dtg::Is(0x1C2A9A,"4d69c0d00100004c0346204d8b5858498b405049c1e307") &&
        dtg::Is(0x1C2AE0,"c57a106818c57a105014") && dtg::Is(0x1C2AFA,"c578104030");
    return dtg::g_b == &dtg::kPublic && dtg::Is(0x1E1BFA,"4d69c0d00100004c0346204d8b5858498b405049c1e307") &&
        dtg::Is(0x1E1C40,"c57a106818c57a105014") && dtg::Is(0x1E1C5A,"c578104030");
}
inline bool FixedBladeBodies(uintptr_t machine, uintptr_t& bodies) {
    if (!dtg::SupportedBuild() || !machine) return false;
    uintptr_t def=0;
    int index=-1;
    uint8_t attached=0;
    if (!dtg::Rd(machine+0x1D70,&def) || !def || !dtg::Rd(def+dtg::g_b->mounted,&attached) || attached ||
        !dtg::Rd(def+dtg::g_b->bodyIndex,&index) || index!=2 ||
        !dtg::Rd(machine+0x1D80,&bodies) || !bodies) return false;
    return true;
}
inline bool ReadBody(uintptr_t bodies, unsigned index, Frame& frame) {
    if (!bodies || index>4) return false;
    const uintptr_t body=bodies+index*0x100;
    struct Column { float x,y,z; };
    Column x,y,z;
    if (!dtg::Rd(body+0x20,&x) || !dtg::Rd(body+0x30,&y) || !dtg::Rd(body+0x40,&z) ||
        !dtg::Rd(body+0x60,&frame.origin)) return false;
    frame.across={x.x,x.y,x.z};
    frame.up={y.x,y.y,y.z};
    frame.forward={z.x,z.y,z.z};
    return true;
}
// K11 v11 defines its cutting face at (0, -.247, 4.990) in body space.
// Keep the existing bound for near-origin frames. Only the known translation
// is valid outside it, whether inferred from the plates or the starting edge.
inline bool KnownOrigin(double up,double forward) {
    return (std::abs(up)<2 && std::abs(forward)<2) ||
        (std::abs(up+.247)<.001 && std::abs(forward-4.990)<.001);
}
inline void ShiftOrigin(Frame& frame,double up,double forward) {
    auto& [p,x,y,z]=frame;
    p.x+=up*y.x+forward*z.x;
    p.y+=up*y.y+forward*z.y;
    p.z+=up*y.z+forward*z.z;
}
// The game's physics transform can be relative to a different origin from the
// blade coordinates in an F8 dump. Recover that origin only from a matching
// pair of unrotated K11 side plates, using the layout of the grade reader.
inline bool PlateFrame(uintptr_t machine, Frame& frame) {
    static const bool layout=blade_midpoint::ShapeLayout();
    uintptr_t def=0,parts=0,shapes=0;
    size_t count=0;
    if (!layout || !dtg::Rd(machine+0x1D70,&def) || !def || !dtg::Rd(def+0x20,&parts) || !parts ||
        !dtg::Rd(parts+2*0x1D0+0x50,&shapes) || !shapes ||
        !dtg::Rd(parts+2*0x1D0+0x58,&count) || count<3 || count>64) return false;
    struct XYZ {float x,y,z;};
    XYZ plates[2]{};
    unsigned seen=0;
    for (size_t i=0;i<count;++i) {
        const auto box=shapes+i*0x80;
        XYZ p,h,q;
        float w;
        if (!dtg::Rd(box,&p)) return false;
        if (!(std::abs(std::abs(p.x)-3.615)<.001)) continue;
        const unsigned side=p.x>0;
        if ((seen&(1u<<side)) || !dtg::Rd(box+0x10,&h) || !dtg::Rd(box+0x30,&q) ||
            !dtg::Rd(box+0x3c,&w) || !(std::abs(h.x-.083)<.001 && std::abs(h.y-1.47)<.001 &&
            std::abs(h.z-.555)<.001 && std::abs(q.x)+std::abs(q.y)+std::abs(q.z)<.0001 &&
            std::abs(std::abs(w)-1)<.0001)) return false;
        plates[side]=p;
        seen|=1u<<side;
    }
    const auto& a=plates[0];
    const auto& b=plates[1];
    if (seen!=3 || !(std::abs(a.y-b.y)<.001 && std::abs(a.z-b.z)<.001)) return false;
    const double dy=a.y-.767,dz=a.z-.920;
    if (!KnownOrigin(dy,dz)) return false;
    ShiftOrigin(frame,dy,dz);
    return true;
}
inline bool Correct(uintptr_t machine, uintptr_t table, uintptr_t accessor, Edge& edge) {
    const auto base=uintptr_t(dtg::g_ib);
    if (!base || !dtg::SupportedBuild() || table!=base+dtg::g_b->scriptTable || accessor!=base+dtg::g_b->scriptPose ||
        std::abs(edge.width-7.4)>.001 || !dtg::g_ml || !dtg::g_ml->MachineName) return true;
    char name[64]{};
    if (!dtg::g_ml->MachineName(machine,name,sizeof name) ||
        !grade_profile::Is(name,"jk_k11_giant")) return true;
    static const bool verified=Layout();
    Frame frame{};
    uintptr_t bodies=0;
    if (!verified || !FixedBladeBodies(machine,bodies) || !ReadBody(bodies,2,frame)) return false;
    if (Resolve(frame,edge)) return true;
    return PlateFrame(machine,frame) && Resolve(frame,edge);
}
// Some K11 physics frames have a shifted origin. During a single sweep
// remember the verified cutting line in blade coordinates, never in world
// coordinates. A later contact still has to match a known plate corner.
struct SweepReference {
    uintptr_t bodies=0;
    double up=0,forward=0;
    bool Learn(const Frame& f,const Edge& centre) {
        if (!f.Orthonormal() || !Valid(centre) || std::abs(centre.width-7.4)>.001 ||
            !(f.across.Dot({centre.dx,centre.dy,centre.dz})>.999)) return false;
        const Vec v{centre.x-f.origin.x,centre.y-f.origin.y,centre.z-f.origin.z};
        if (!(std::abs(v.Dot(f.across))<.005)) return false;
        up=v.Dot(f.up)+1.0135;
        forward=v.Dot(f.forward)-.930;
        return KnownOrigin(up,forward);
    }
    void Begin(uintptr_t machine,const Edge& centre) {
        bodies=0;
        Frame f{};
        uintptr_t ptr=0;
        if (Layout() && FixedBladeBodies(machine,ptr) && ReadBody(ptr,2,f) && Learn(f,centre))
            bodies=ptr;
    }
    bool Corner(Frame f,Edge& contact) const {
        if (!Valid(contact) || !f.Orthonormal()) return false;
        auto& [p,x,y,z]=f;
        const Vec v{contact.x-p.x,contact.y-p.y,contact.z-p.z};
        if (!(std::abs(std::abs(v.Dot(x))-3.615)<.005)) return false;
        ShiftOrigin(f,up,forward);
        return Resolve(f,contact);
    }
    bool Recover(uintptr_t machine,Edge& contact) const {
        uintptr_t ptr=0;
        Frame f{};
        return bodies && FixedBladeBodies(machine,ptr) && ptr==bodies &&
            ReadBody(ptr,2,f) && Corner(f,contact);
    }
};
} // namespace blade_midpoint

// The 627F reports the lowest corner of any shape on its bowl. A little roll makes that a side cutter or
// cheek, and a little pitch makes it the back of the floor. Work out the real lip from the loaded shapes,
// but only after repeating the game's own answer from the same shapes. Nothing is guessed on a mismatch.
namespace scraper_lip {
using blade_midpoint::Vec;
using blade_midpoint::Frame;
inline constexpr float kWidth=3.16f;
inline constexpr int kBody=4;
struct Box {
    float centre[3], pad0, half[3], pad1, rest[4], q[4];
    // The two bottom and two top corners the grade reader tests, in body coordinates.
    Vec Corner(int i) const {
        const double y=(i&1?1:-1)*double(half[1]), z=(i&2?1:-1)*double(half[2]);
        const double a=q[0],b=q[1],c=q[2],w=q[3];
        return {centre[0]+2*(a*b-c*w)*y+2*(a*c+b*w)*z,
                centre[1]+(1-2*(a*a+c*c))*y+2*(b*c-a*w)*z,
                centre[2]+2*(b*c+a*w)*y+(1-2*(a*a+b*b))*z};
    }
};
static_assert(sizeof(Box)==0x40 && offsetof(Box,half)==0x10 && offsetof(Box,q)==0x30);
inline Vec World(const Frame& f,Vec v) {
    return {f.origin.x+v.x*f.across.x+v.y*f.up.x+v.z*f.forward.x,
            f.origin.y+v.x*f.across.y+v.y*f.up.y+v.z*f.forward.y,
            f.origin.z+v.x*f.across.z+v.y*f.up.z+v.z*f.forward.z};
}
// The middle of the cutting lip in body coordinates: the bottom front corner of the one tilted lip plate.
inline bool Find(const Box* boxes,size_t count,Vec& lip) {
    if (count!=12) return false;
    const Box* plate=nullptr;
    for (size_t i=0;i<count;++i) {
        const auto& b=boxes[i];
        for (float v:b.centre) if (!std::isfinite(v)) return false;
        for (float v:b.half) if (!std::isfinite(v) || v<=0) return false;
        const double n=double(b.q[0])*b.q[0]+double(b.q[1])*b.q[1]+double(b.q[2])*b.q[2]+double(b.q[3])*b.q[3];
        if (!(std::abs(n-1)<.001)) return false;
        if (!(std::abs(b.half[0]-1.54f)<.001f && std::abs(b.half[1]-.02f)<.001f && std::abs(b.half[2]-.22f)<.001f)) continue;
        // Six degrees nose down about the width, centred on the bowl.
        if (plate || !(std::abs(b.centre[0])<.001f && std::abs(b.q[1])<.0005f && std::abs(b.q[2])<.0005f &&
            std::abs(b.q[0]*b.q[3]-.05226f)<.0005f)) return false;
        plate=&b;
    }
    if (!plate) return false;
    lip=plate->Corner(2);
    return true;
}
inline bool Resolve(const Frame& f,const Box* boxes,size_t count,Edge& edge) {
    Vec lip{};
    if (!f.Orthonormal() || !Valid(edge) || std::abs(edge.width-kWidth)>.001f ||
        !(f.across.Dot({edge.dx,edge.dy,edge.dz})>.999) || !Find(boxes,count,lip)) return false;
    double lowest=std::numeric_limits<double>::infinity();
    for (size_t i=0;i<count;++i) for (int k=0;k<4;++k) lowest=std::min(lowest,World(f,boxes[i].Corner(k)).y);
    if (!(std::abs(edge.y-lowest)<.003)) return false;
    bool matched=false;
    for (size_t i=0;i<count && !matched;++i) for (int k=0;k<4;++k) {
        const auto p=World(f,boxes[i].Corner(k));
        if (std::hypot(p.x-edge.x,p.y-edge.y,p.z-edge.z)<.005) {matched=true;break;}
    }
    if (!matched) return false;
    const auto p=World(f,lip);
    edge.x=p.x;edge.y=p.y;edge.z=p.z;
    return Valid(edge);
}
inline bool Named(uintptr_t machine,float width) {
    if (std::abs(width-kWidth)>.001f || !dtg::g_ml || !dtg::g_ml->MachineName) return false;
    char name[64]{};
    return dtg::g_ml->MachineName(machine,name,sizeof name) &&
        grade_profile::Is(name,"scraper_627f");
}
inline bool Read(uintptr_t machine,Frame& f,Box (&boxes)[12]) {
    static const bool layout=blade_midpoint::Layout() &&
        blade_midpoint::ShapeLayout();
    uintptr_t def=0,bodies=0,parts=0,shapes=0;
    size_t count=0;
    int index=-1;
    uint8_t attached=0;
    if (!layout || !machine || !dtg::Rd(machine+0x1D70,&def) || !def || !dtg::Rd(def+dtg::g_b->mounted,&attached) || attached ||
        !dtg::Rd(def+dtg::g_b->bodyIndex,&index) || index!=kBody || !dtg::Rd(machine+0x1D80,&bodies) || !bodies ||
        !dtg::Rd(def+0x20,&parts) || !parts || !dtg::Rd(parts+kBody*0x1D0+0x50,&shapes) || !shapes ||
        !dtg::Rd(parts+kBody*0x1D0+0x58,&count) || count!=12) return false;
    const uintptr_t body=bodies+kBody*0x100;
    struct Column { float x,y,z; } x,y,z;
    if (!dtg::Rd(body+0x20,&x) || !dtg::Rd(body+0x30,&y) || !dtg::Rd(body+0x40,&z) ||
        !dtg::Rd(body+0x60,&f.origin)) return false;
    f.across={x.x,x.y,x.z};f.up={y.x,y.y,y.z};f.forward={z.x,z.y,z.z};
    for (size_t i=0;i<count;++i) if (!dtg::Rd(shapes+i*0x80,&boxes[i])) return false;
    return true;
}
// Leaves the game's reading alone when the lip cannot be confirmed. Guidance still works from it, and
// Confirm keeps tracking off.
inline void Correct(uintptr_t machine,Edge& edge) {
    Frame f{};
    Box boxes[12];
    if (Named(machine,edge.width) && Read(machine,f,boxes)) Resolve(f,boxes,12,edge);
}
// The caller already knows this is the reviewed 627F. The edge must sit on its lip, at its exact width.
inline bool Confirm(uintptr_t machine,const Edge& edge) {
    if (!(std::abs(edge.width-kWidth)<=.001f)) return false;
    Frame f{};
    Box boxes[12];
    Vec lip{};
    if (!Read(machine,f,boxes) || !f.Orthonormal() || !Find(boxes,12,lip)) return false;
    const auto p=World(f,lip);
    return std::hypot(p.x-edge.x,p.y-edge.y,p.z-edge.z)<.005;
}
} // namespace scraper_lip

// Some dozer blades are a row of separate boxes: a middle plate, swept segments and side plates. The game
// reports the middle of whichever box is lowest, so the least roll moves its answer metres to one side.
// Use the bottom of the middle plate instead, once the game's own answer has been repeated from the same boxes.
// Only the machine the player sits in is named here. A single plate across the whole blade is left alone.
// A bucket has the same trouble: its side walls and teeth are separate boxes, so on a slope the game answers with
// one of them. A bucket also curls, so its lowest line changes. Use that line at the middle of its width.
namespace blade_row {
using blade_midpoint::Vec;
using blade_midpoint::Frame;
using scraper_lip::Box;
inline constexpr size_t kMax=64;
inline std::atomic<uintptr_t> machine{0};
inline std::atomic<int> body{-1};
inline std::atomic<bool> bucket{false};
inline void Use(uintptr_t m,int index,bool curls=false) {
    machine=0;
    body=index;
    bucket=curls;
    machine=index>=0 && index<128 ? m : 0;
}
inline double Lowest(const Box& b,Vec& at) {
    at=b.Corner(0);
    for (int k=1;k<4;++k) if (const auto p=b.Corner(k); p.y<at.y) at=p;
    return at.y;
}
inline bool Sound(const Box& b) {
    for (float v:b.centre) if (!std::isfinite(v)) return false;
    for (float v:b.half) if (!std::isfinite(v) || v<=0) return false;
    const double n=double(b.q[0])*b.q[0]+double(b.q[1])*b.q[1]+double(b.q[2])*b.q[2]+double(b.q[3])*b.q[3];
    return std::abs(n-1)<.001;
}
// The lowest line across a bucket in this pose, at the middle of its width, in body coordinates. The box it
// comes from must sit in the middle or have a twin on the other side, or the middle is not known.
inline bool FindBucket(const Frame& f,const Box* boxes,size_t count,Vec& line) {
    if (count<2 || count>kMax) return false;
    double lowest=std::numeric_limits<double>::infinity();
    size_t from=0;
    int corner=0;
    for (size_t i=0;i<count;++i) {
        if (!Sound(boxes[i])) return false;
        for (int k=0;k<4;++k) {
            const auto p=boxes[i].Corner(k);
            // Height without the sideways part, so a slope cannot favour one side.
            if (const double y=p.y*f.up.y+p.z*f.forward.y; y<lowest) {lowest=y;from=i;corner=k;}
        }
    }
    const auto p=boxes[from].Corner(corner);
    bool middle=std::abs(p.x)<=.005;
    for (size_t i=0;i<count && !middle;++i) {
        const auto q=boxes[i].Corner(corner);
        middle=std::abs(q.x+p.x)<.002 && std::abs(q.y-p.y)<.002 && std::abs(q.z-p.z)<.002 &&
            std::abs(boxes[i].half[0]-boxes[from].half[0])<.002f;
    }
    line={0,p.y,p.z};
    return middle;
}
// The middle of the cutting edge in body coordinates.
inline bool Find(const Box* boxes,size_t count,Vec& line) {
    if (count<2 || count>kMax) return false;
    double middle=std::numeric_limits<double>::infinity(),lowest=middle;
    bool row=false;
    for (size_t i=0;i<count;++i) {
        const auto& b=boxes[i];
        if (!Sound(b)) return false;
        Vec p{};
        const double low=Lowest(b,p);
        lowest=std::min(lowest,low);
        row|=std::abs(b.centre[0])>.005f;
        if (std::abs(b.centre[0])<=.06f && b.half[0]>=.5f && std::abs(b.q[1])<.0005f && std::abs(b.q[2])<.0005f && low<middle) {
            middle=low;
            line={0,p.y,p.z};
        }
    }
    // A middle plate well above its neighbours is not the edge that cuts.
    return row && middle-lowest<=.025;
}
inline bool Resolve(const Frame& f,const Box* boxes,size_t count,Edge& edge,bool curls=false) {
    Vec line{};
    if (!f.Orthonormal() || !Valid(edge) || !(f.across.Dot({edge.dx,edge.dy,edge.dz})>.999) ||
        !(curls ? FindBucket(f,boxes,count,line) : blade_row::Find(boxes,count,line))) return false;
    double lowest=std::numeric_limits<double>::infinity();
    bool matched=false;
    for (size_t i=0;i<count;++i) for (int k=0;k<4;++k) {
        const auto p=scraper_lip::World(f,boxes[i].Corner(k));
        lowest=std::min(lowest,p.y);
        matched|=std::hypot(p.x-edge.x,p.y-edge.y,p.z-edge.z)<.005;
    }
    if (!matched || !(std::abs(edge.y-lowest)<.003)) return false;
    const auto p=scraper_lip::World(f,line);
    auto out=edge;
    out.x=p.x;out.y=p.y;out.z=p.z;
    if (!Valid(out)) return false;
    edge=out;
    return true;
}
// Leaves the game's reading alone on any mismatch. The centre check then keeps tracking off.
inline void Correct(uintptr_t m,Edge& edge) {
    if (!m || machine!=m) return;
    static const bool layout=blade_midpoint::Layout() &&
        blade_midpoint::ShapeLayout();
    uintptr_t def=0,bodies=0,parts=0,shapes=0;
    size_t count=0;
    int index=-1;
    uint8_t attached=0;
    if (!layout || !dtg::Rd(m+0x1D70,&def) || !def || !dtg::Rd(def+dtg::g_b->mounted,&attached) || attached ||
        !dtg::Rd(def+dtg::g_b->bodyIndex,&index) || index<0 || index!=body || !dtg::Rd(m+0x1D80,&bodies) || !bodies ||
        !dtg::Rd(def+0x20,&parts) || !parts || !dtg::Rd(parts+index*0x1D0+0x50,&shapes) || !shapes ||
        !dtg::Rd(parts+index*0x1D0+0x58,&count) || count<2 || count>kMax) return;
    const uintptr_t at=bodies+index*0x100;
    struct Column { float x,y,z; } x,y,z;
    Frame f{};
    if (!dtg::Rd(at+0x20,&x) || !dtg::Rd(at+0x30,&y) || !dtg::Rd(at+0x40,&z) || !dtg::Rd(at+0x60,&f.origin)) return;
    f.across={x.x,x.y,x.z};f.up={y.x,y.y,y.z};f.forward={z.x,z.y,z.z};
    Box boxes[kMax];
    for (size_t i=0;i<count;++i) if (!dtg::Rd(shapes+i*0x80,&boxes[i])) return;
    blade_row::Resolve(f,boxes,count,edge,bucket);
}
} // namespace blade_row

inline bool Pose(uintptr_t machine, Edge* edge, Edge* raw=nullptr) {
    using Accessor = bool (*)(uintptr_t, Edge*);
    uintptr_t table = 0;
    Accessor get = nullptr;
    if (!dtg::g_b || !dtg::g_b->poseSlot || !machine || !dtg::Rd(machine, &table) || !table ||
        !dtg::Rd(table + dtg::g_b->poseSlot, &get) || !get) return false;
    __try {
        if (!get(machine, edge) || !Valid(*edge)) return false;
        if (raw) *raw=*edge;
        if (!blade_midpoint::Correct(machine,table,uintptr_t(get),*edge)) return false;
        if (dtg::SupportedBuild() && uintptr_t(get)==uintptr_t(dtg::g_ib)+dtg::g_b->scriptPose) {
            scraper_lip::Correct(machine,*edge);
            blade_row::Correct(machine,*edge);
        }
        return true;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// HookCall changes just the displacement of this call for the lifetime of the game.
// Check the original target until installation succeeds, then require that exact redirect.
inline std::atomic<uint64_t> holdDisplacement{UINT64_MAX};
inline bool ReadHoldDisplacement(uint32_t& value) {
    return dtg::SupportedBuild() && dtg::Is(dtg::g_b->holdSite, "e8") &&
           dtg::Rd(uintptr_t(dtg::g_ib) + dtg::g_b->holdSite + 1, &value);
}
inline bool Supported() {
    uint32_t displacement = 0;
    if (!ReadHoldDisplacement(displacement)) return false;
    const auto installed = holdDisplacement.load();
    const uint32_t expected = installed == UINT64_MAX ?
        dtg::g_b->holdTarget - (dtg::g_b->holdSite + 5) : uint32_t(installed);
    if (displacement != expected) return false;
    if (dtg::Staging()) {
        return dtg::Is(0xC48E8A, "41ff9080020000") && dtg::Is(0xC493B9, "ff9080020000") &&
            dtg::Is(0x10A9ACB, "488d8604060000") && dtg::Is(0x10A9AEB, "488d8600060000") &&
            dtg::Is(0x10A9AF7, "488d86f0050000");
    }
    return dtg::g_b == &dtg::kPublic &&
        dtg::Is(0xD2B8AA, "41ff9078020000") && dtg::Is(0xD2BDD9, "ff9078020000") &&
        dtg::Is(0x11BE86F, "488d8704060000") && dtg::Is(0x11BE88D, "488d8700060000") &&
        dtg::Is(0x11BE899, "488d87f0050000");
}
inline bool SiteReady(uintptr_t site, bool allowStakes) {
    float step = 0;
    const auto stakes = dtg::StakeObject(site);
    if (!stakes || !dtg::Rd(stakes + 0x42C, &step) || !(std::abs(step - .02f) < 1e-5f)) return false;
    for (int i = 0; i < 8; ++i) {
        const uintptr_t v = stakes + 8 + i * 32;
        uintptr_t first = 0, last = 0;
        if (!dtg::Rd(v, &first) || !dtg::Rd(v + 8, &last)) return false;
        if (dtg::SupportedBuild()) {
            if (last && (!allowStakes || !first || last > 256)) return false;
            continue;
        }
        if (last < first) return false;
        // Native groups may be populated, but the same 25c7 layout must still be present.
        if (first != last && (!allowStakes || !first || (last-first)%24 || (last-first)/24 > 256)) return false;
    }
    return true;
}

inline bool Empty(uintptr_t site) { return SiteReady(site,false); }

// Centre the approach on the cutting edge. The camera selects which way to
// travel along its perpendicular. Level centreline, 6% bank, 12 m transitions.
inline stake::Feature Road(const Edge& e, double heading, double ground) {
    const double angle = heading * align::kPi / 180;
    const double len = std::hypot(e.dx, e.dz);
    double x = -e.dz / len, z = e.dx / len;
    if (x * std::sin(angle) - z * std::cos(angle) < 0) { x = -x; z = -z; }
    stake::Feature f;
    f.name = "Blue road (zero stakes)";
    auto add = [&](double along, double side) {
        const int n = int(f.pts.size()) + 1;
        f.pts.push_back({e.x + along*x - side*z, e.z + along*z + side*x, ground, n, uint32_t(n), 20, 6});
    };
    add(-10, 0); add(35, 0); add(35, 45);
    return f;
}
inline align::Alignment Alignment(const stake::Feature& f) {
    return align::Build(f, 0, [](const stake::P& p) { return p.r; }, 5);
}
inline bank::Surface Surface(const align::Alignment& a) {
    auto s = bank::Make(a, [](const align::Bend& b) { return b.pi.b; }, 12, 1, nullptr, {8,8});
    s.halfWidth = 4;
    return s;
}
inline bool Target(const bank::Surface& s, double x, double z, double* y, double extra=0, double halfBlade=0) {
    bank::Where w;
    if (!bank::Locate(s,x,z,&w)) return false;
    // Only an accepted lateral tip may continue the bank. Clamping its
    // height at the shoulder flattens the commanded tilt on wide blades.
    const double half=bank::HalfAt(s,w.s,2*s.halfWidth,w.off);
    const double margin=junction::Road::TipMargin(extra,halfBlade,half);
    if (!junction::Road::ContainsAt(s,2*s.halfWidth,w,x,z,margin)) return false;
    *y=w.base + bank::Rise(s,w.s,w.off);
    return std::isfinite(*y);
}

// Match GradeReadout's sign, tip order and offset. Preserve native pitch,
// roll, tool and scale data. Never output a partial set of blade errors.
struct Errors { float plus, minus, centre; };
inline bool Sample(const bank::Surface& s, const Edge& e, float offset, Errors* out, double tipAllowance=0) {
    if (!out || !Valid(e) || !std::isfinite(offset)) return false;
    const double arm=e.width*.5;
    if (!junction::Road::LocalBlade(s,2*s.halfWidth,e.x,e.z,arm*e.dx,arm*e.dz,tipAllowance,arm)) return false;
    auto at = [&](float arm, float* error) {
        double y;
        if (!Target(s, e.x + arm*e.dx, e.z + arm*e.dz, &y, arm==0 ? 0 : tipAllowance, std::abs(arm))) return false;
        *error = float(e.y + arm*e.dy) - float(y) - offset;
        return std::isfinite(*error);
    };
    Errors r;
    if (!at(0, &r.centre) || !at(e.width/2, &r.plus) || !at(-e.width/2, &r.minus)) return false;
    *out = r;
    return true;
}

// A directly selected pad owns only the displayed faces, even if one or
// more roads join it. Keep the snapshot independent of editor rebuilds.
struct PadSurface {
    size_t feature;
    stake::Feature top;
    std::vector<padtrim::Edge> boundary;
    PadSurface(size_t index, const stake::Feature& f) : feature(index), top(f) {
        padtrim::Edges(top.tri,&boundary,nullptr);
    }
    bool Height(double x,double z,double* y,double* gx=nullptr,double* gz=nullptr) const {
        return std::isfinite(x) && std::isfinite(z) && stake::PadTop(top,x,z,y,gx,gz) &&
            std::isfinite(*y) && (!gx || std::isfinite(*gx)) && (!gz || std::isfinite(*gz));
    }
    // Three good heights can still bridge a notch or a trimmed gap. Test
    // each interval between outline crossings without allocating on a tick.
    bool Continuous(double x,double z,double dx,double dz) const {
        double start=0;
        while (start<1) {
            double end=1;
            for (auto [i,j] : boundary) {
                const auto& a=top.pts[i];
                const auto& b=top.pts[j];
                const double ex=b.x-a.x, ez=b.z-a.z, det=dx*ez-dz*ex;
                if (det==0) continue;
                const double t=((a.x-x)*ez-(a.z-z)*ex)/det;
                if (t<=start+1e-9 || t>=end) continue;
                const double u=((a.x-x)*dz-(a.z-z)*dx)/det;
                if (u>=-1e-9 && u<=1+1e-9) end=t;
            }
            const double mid=(start+end)*.5;
            double y;
            if (!Height(x+mid*dx,z+mid*dz,&y)) return false;
            start=end;
        }
        return true;
    }
};

// Shared endpoints form a single tracking path, without refitting either road.
// Station increases along the path even when adjacent roads were drawn in opposite directions.
struct RoadChain {
    struct Section {
        bank::Surface road;
        double origin, direction;
        size_t parent=SIZE_MAX;
        bool enterAtEnd=false;
        uint32_t element=0;      // list positions can change while tracking. IDs do not.
        // The two end planes diverge on the outside of a small bend. Measure only
        // within each road's side limits, on the short wedge between those planes.
        bool Past(bool end,double x,double z,double allowance,double arm,double& distance,double& y) const {
            const double st=end ? road.total : 0.;
            double px,pz,tx,tz;
            if (!bank::At(road,st,&px,&pz,&y,&tx,&tz)) return false;
            distance=((x-px)*tx+(z-pz)*tz)*(end ? 1 : -1);
            if (!(distance>=0 && distance<=.35)) return false;
            const double off=(z-pz)*tx-(x-px)*tz;
            const double half=bank::HalfAt(road,st,2*road.halfWidth,off);
            if (std::abs(off)>half+junction::Road::TipMargin(allowance,arm,half)) return false;
            y+=bank::Rise(road,st,off);
            return std::isfinite(y);
        }
    };
    std::vector<Section> parts;
    const Section* At(double x,double z,double allowance,double arm,double& station,double& y) const {
        const Section* found=nullptr;
        for (const auto& part : parts) {
            const auto& s=part.road;
            bank::Where w;
            if (!bank::Locate(s,x,z,&w)) continue;
            const double margin=junction::Road::TipMargin(allowance,arm,bank::HalfAt(s,w.s,2*s.halfWidth,w.off));
            if (!junction::Road::ContainsAt(s,2*s.halfWidth,w,x,z,margin)) continue;
            const double at=part.origin+part.direction*w.s;
            const double height=w.base+bank::Rise(s,w.s,w.off);
            if (!std::isfinite(height)) return nullptr;
            // Slight bends overlap at the end planes. Refuse a folded-back stretch or conflicting heights.
            if (found) {
                if (std::abs(at-station)>junction::Road::LocalReach(arm) || std::abs(height-y)>.05) return nullptr;
                continue;
            }
            found=&part; station=at; y=height;
        }
        if (found) return found;
        for (const auto& b : parts) {
            if (b.parent==SIZE_MAX) continue;
            const auto& a=parts[b.parent];
            const bool end=a.direction==b.direction ? !b.enterAtEnd : b.enterAtEnd;
            double da,db,ya,yb;
            if (!a.Past(end,x,z,allowance,arm,da,ya) || !b.Past(b.enterAtEnd,x,z,allowance,arm,db,yb) ||
                !(da+db>0 && da+db<=.35) || std::abs(ya-yb)>.05) continue;
            if (found) return nullptr;
            station=a.origin+(end ? a.direction*a.road.total : 0);
            y=std::lerp(ya,yb,da/(da+db));
            found=da<db ? &a : &b;
        }
        return found;
    }
    bool SampleBlade(const Edge& e, double allowance, junction::Fork::Blade& b) const {
        const double arm=e.width*.5, dx=arm*e.dx, dz=arm*e.dz;
        double centre, plus, minus;
        const auto* mid=At(e.x,e.z,0,0,centre,b.centre);
        const auto* a=At(e.x+dx,e.z+dz,allowance,arm,plus,b.plus);
        const auto* c=At(e.x-dx,e.z-dz,allowance,arm,minus,b.minus);
        const double reach=junction::Road::LocalReach(std::hypot(dx,dz));
        if (!mid || !a || !c || std::abs(plus-centre)>reach || std::abs(minus-centre)>reach) return false;
        auto local=[&](const Section* part) {
            const auto& s=part->road;
            return junction::Road::LocalBlade(s,2*s.halfWidth,e.x,e.z,dx,dz,allowance,arm);
        };
        return local(mid) && (a==mid || local(a)) && (c==mid || c==a || local(c));
    }
};

struct Run {
    uintptr_t site, machine;
    bank::Surface road;
    std::shared_ptr<const junction::Network> fork;
    double tipAllowance = 0;
    bool project = false; // Ctrl+F1 still requires a completely empty site.
    std::shared_ptr<const junction::PadTransition> pad;
    double workingOffset = 0; // immutable vertical translation for this armed pass
    std::shared_ptr<const PadSurface> directPad;
    std::shared_ptr<const RoadChain> chain;
    // The machine tick never reads terrain or mutable editor state.
    struct Slope {
        road_slope::Settings settings;
        std::shared_ptr<const eg::Grid> grid;
        int side=0, direction=0; // left/right, cut/fill
        unsigned revision=0;
        uint64_t shared=0;
    } slope;
    // Optional adjacent faces for reduce-only excavator guidance. Never
    // consulted by Target/Sample for powered tools or explicit face locks.
    Slope adjacent;
    size_t Feature() const { return directPad ? directPad->feature : road.feature; }
    int Area() const { return directPad ? directPad->top.area : road.area; }
    bool Ready() const { return SiteReady(site,project); }
};

// Identify the surface that supplies the centre height. A pad has no
// station. A road reference points into the immutable armed run.
struct Location {
    const bank::Surface* road = nullptr;
    double station = 0, x = 0, z = 0;
    const PadSurface* pad = nullptr;
    const RoadChain* chain = nullptr;
    bool SameStretch(const Location& next, double padding=0) const {
        if (chain || next.chain) return chain==next.chain && road && next.road &&
            std::abs(station-next.station)<=junction::Road::LocalReach(std::hypot(x-next.x,z-next.z))+padding;
        if (pad || next.pad) return pad==next.pad && pad->Continuous(x,z,next.x-x,next.z-z);
        return road==next.road && (!road || bank::StationGap(*road,station,next.station) <=
            junction::Road::LocalReach(std::hypot(x-next.x,z-next.z))+padding);
    }
};
inline Location CentreLocation(const Run& run, const Edge& edge) {
    Location here{nullptr,0,edge.x,edge.z};
    if (run.directPad) { here.pad=run.directPad.get(); return here; }
    if (run.chain) {
        here.chain=run.chain.get();
        double y;
        if (auto part=run.chain->At(edge.x,edge.z,0,0,here.station,y)) here.road=&part->road;
        return here;
    }
    const bank::Surface* road=&run.road;
    bank::Where w;
    if (run.slope.grid) {
        if (bank::Locate(*road,edge.x,edge.z,&w)) { here.road=road; here.station=w.s; }
        return here;
    }
    if (run.pad) {
        double y;
        if (stake::PadTop(run.pad->pad,edge.x,edge.z,&y)) return here;
        road=&run.pad->road.surface;
    } else if (run.fork) {
        const auto* fork=run.fork->At(edge.x,edge.z);
        if (!fork) return here;
        road=bank::Locate(fork->main.surface,edge.x,edge.z,&w) && fork->main.Contains(w,edge.x,edge.z)
            ? &fork->main.surface : &fork->branch.surface;
        // Different links may own copies of the same fitted road.
        for (const auto* member : run.fork->roads)
            if (member->surface.feature==road->feature) { road=&member->surface; break; }
    }
    if (bank::Locate(*road,edge.x,edge.z,&w)) { here.road=road; here.station=w.s; }
    return here;
}
// No extension around the road ends, across a fitted top or onto the other side.
inline bool SlopePoint(const Run& run, const eg::Grid& grid, road_slope::Settings settings,
                       double x, double z, int& side, int& direction, double& y, double& station) {
    const auto& road=run.road;
    bank::Where w;
    if (!bank::Locate(road,x,z,&w) || !junction::Road::ContainsAt(road,2*road.halfWidth,w,x,z,settings.reach) ||
        std::abs((x-w.fx)*w.tx+(z-w.fz)*w.tz)>1e-5) return false;
    const int sign=w.off>0 ? 1 : -1;
    const double half=bank::HalfAt(road,w.s,2*road.halfWidth,w.off);
    const double d=std::abs(w.off)-half;
    if (d<0 || (!side && d<=1e-7) || (side && side!=sign)) return false;
    const double dx=-sign*w.tz, dz=sign*w.tx;
    bank::Edge edge{w.fx+dx*half,w.fz+dz*half,w.base+bank::Rise(road,w.s,sign*half)};
    double top;
    if (run.pad && (run.pad->Height(x,z,&top) || !run.pad->Height(edge.x,edge.z,&edge.y))) return false;
    if (run.fork && (run.fork->Height(x,z,&top) || !run.fork->Height(edge.x,edge.z,&edge.y))) return false;
    const auto section=road_slope::Trace(grid,settings,edge,dx,dz,[&](const bank::Edge& p) {
        return (run.pad && run.pad->Height(p.x,p.z,&top)) || (run.fork && run.fork->Height(p.x,p.z,&top));
    });
    if (!(section.length>0) || d>section.length+1e-7 || direction*section.rate<0) return false;
    station=w.s;
    side=sign;
    direction=section.rate>0 ? 1 : -1;
    y=section.At(d).y;
    return std::isfinite(y);
}
// The whole edge must fit one local face. Do not use the road-top tip allowance.
inline bool SlopeBlade(const Run& run, const eg::Grid& grid, road_slope::Settings settings,
                       const Edge& e, int& side, int& direction, Errors& errors) {
    if (!Valid(e) || !settings.Enabled() || run.directPad || run.chain) return false;
    double centre=0;
    auto sample=[&](double arm,float& error) {
        double y,st;
        if (!SlopePoint(run,grid,settings,e.x+arm*e.dx,e.z+arm*e.dz,side,direction,y,st)) return false;
        if (!arm) centre=st;
        else if (bank::StationGap(run.road,centre,st)>junction::Road::LocalReach(std::abs(arm))) return false;
        error=float(e.y+arm*e.dy-y);
        return std::isfinite(error);
    };
    Errors result{};
    if (!sample(0,result.centre)) return false;
    const double half=e.width*.5;
    for (double arm=.5;arm<half;arm+=.5) {
        float check;
        if (!sample(arm,check) || !sample(-arm,check)) return false;
    }
    if (!sample(half,result.plus) || !sample(-half,result.minus)) return false;
    errors=result;
    return true;
}
inline int AdjacentFace(const Run& run,const Edge& e,Errors& errors) {
    const auto& s=run.adjacent;
    if (!s.grid || run.slope.grid || run.workingOffset!=0) return 0;
    int side=0,direction=0;
    return SlopeBlade(run,*s.grid,s.settings,e,side,direction,errors) ? side*(direction>0 ? 1 : 2) : 0;
}
inline bool Target(const Run& run, double x, double z, double* y) {
    if (!y) return false;
    double station;
    if (const auto& s=run.slope; s.grid) {
        int side=s.side, direction=s.direction;
        if (!SlopePoint(run,*s.grid,s.settings,x,z,side,direction,*y,station)) return false;
        *y+=run.workingOffset;
        return std::isfinite(*y);
    }
    const bool ok = run.chain ? run.chain->At(x,z,0,0,station,*y)!=nullptr :
        run.directPad ? run.directPad->Height(x,z,y) :
        run.pad ? run.pad->Height(x,z,y) :
        run.fork ? run.fork->Height(x,z,y) : Target(run.road,x,z,y);
    if (ok) *y += run.workingOffset;
    return ok && std::isfinite(*y);
}
inline bool Gradient(const Run& run, double x, double z, double* y, double* dx, double* dz) {
    if (!y) return false;
    double station;
    if (run.slope.grid) {
        if (!Target(run,x,z,y)) return false;
        auto gradient=[&](double sx,double sz,double* out) {
            if (!out) return true;
            double a,b;
            if (!Target(run,x+sx,z+sz,&a) || !Target(run,x-sx,z-sz,&b)) return false;
            *out=(a-b)/.02;
            return true;
        };
        return gradient(.01,0,dx) && gradient(0,.01,dz);
    }
    const auto* part=run.chain ? run.chain->At(x,z,0,0,station,*y) : nullptr;
    const bool ok = run.chain ? part && bank::HeightGrad(part->road,x,z,y,dx,dz) :
        run.directPad ? run.directPad->Height(x,z,y,dx,dz) :
        run.pad ? run.pad->HeightGrad(x,z,y,dx,dz) :
        run.fork ? run.fork->HeightGrad(x,z,y,dx,dz) :
        Target(run.road,x,z,y) && bank::HeightGrad(run.road,x,z,y,dx,dz);
    if (ok) *y += run.workingOffset;
    return ok && std::isfinite(*y);
}
// A straight edge can have its centre and both tips on design and still cut a crown between them.
// Visit each place it crosses one, as metres from the centre toward the plus tip.
template<class Visit>
inline void CrownCrossings(const bank::Surface& s, const Edge& e, Visit visit) {
    if (!s.Ridge() || !Valid(e)) return;
    auto locate = [&](double arm, bank::Where& w) { return bank::Locate(s,e.x+arm*e.dx,e.z+arm*e.dz,&w); };
    bank::Where centre, tip, mid;
    if (!locate(0,centre)) return;
    for (const double arm : {e.width*.5,-e.width*.5}) {
        if (!locate(arm,tip) || !(centre.off*tip.off < 0)) continue;
        double inner=0, outer=arm;
        for (int i=0;i<14;++i) {
            const double at=(inner+outer)*.5;
            if (!locate(at,mid)) break;
            (mid.off*centre.off > 0 ? inner : outer)=at;
        }
        // Midway between two legs the side also changes, with no crown there.
        if (!locate(inner,mid) || std::abs(mid.off) > .01) continue;
        const auto lanes=bank::LanesAt(s,mid.s);
        if (lanes.right-lanes.left > 1e-9) visit(inner);
    }
    // A centre exactly on the survey line is on neither side.
    if (centre.off==0 && locate(e.width*.5,tip) && locate(-e.width*.5,mid) && tip.off*mid.off < 0) {
        const auto lanes=bank::LanesAt(s,centre.s);
        if (lanes.right-lanes.left > 1e-9) visit(0.);
    }
}
// The same on whatever surface this run follows, with the target height there.
template<class Visit>
inline void Crowns(const Run& run, const Edge& e, Visit visit) {
    auto on = [&](const bank::Surface& s) {
        CrownCrossings(s,e,[&](double arm) {
            double y;
            if (Target(run,e.x+arm*e.dx,e.z+arm*e.dz,&y)) visit(arm,y);
        });
    };
    if (run.directPad || run.slope.grid) return;
    if (run.chain) for (const auto& part : run.chain->parts) on(part.road);
    else if (run.pad) on(run.pad->road.surface);
    else if (run.fork) for (const auto* road : run.fork->roads) on(road->surface);
    else on(run.road);
}
// The edge's height above the nearest crown under it, or infinity.
inline double CrownGap(const Run& run, const Edge& e) {
    double gap=std::numeric_limits<double>::infinity();
    Crowns(run,e,[&](double arm, double y) { gap=std::min(gap,e.y+arm*e.dy-y); });
    return gap;
}
// The straight line a blade follows across a crown: its centre and tips stand this far above their own
// design heights. It depends on the surface and where the edge is, never on its present height or tilt, so
// raising the target by it adds no feedback. 0 where one plane or no crown is under the edge.
struct CrownLine {
    double centre=0, tip=0;
    // Errors measured from that line. Both clearances are 0 or more, so a cut never reads shallower.
    Errors From(const Errors& e) const { return {float(e.plus-tip),float(e.minus-tip),float(e.centre-centre)}; }
};
inline CrownLine LineOver(const Run& run, const Edge& e, const Errors& err) {
    CrownLine line;
    bool astride=false;
    Crowns(run,e,[&](double arm, double y) {
        astride=true;
        // How far the crown stands above the line that puts the centre on design with the tips balanced.
        if (arm) line.centre=std::max(line.centre,err.centre+(double(err.plus)-err.minus)*arm/e.width-(e.y+arm*e.dy-y));
    });
    if (astride) line.tip=std::max(0.,(double(err.plus)+err.minus)*.5-err.centre+line.centre);
    return line;
}
// The least signed height of a straight lip over the design under it. A roll against the crossfall puts it
// at one tip, which can be the higher of the two, and a crown or fold puts it anywhere between. The caller
// has already sampled the centre and both tips. A point past the shoulder that is not on the design by
// itself is skipped, because the bank runs on straight from there to the tip.
inline double LipClearance(const Run& run, const Edge& e, const Errors& err) {
    const double half=e.width*.5;
    auto over=[&](double arm) {
        const double x=e.x+arm*e.dx, z=e.z+arm*e.dz;
        double y;
        const bool plain=!run.fork && !run.pad && !run.directPad && !run.slope.grid;
        double station;
        const bool ok=run.chain ? run.chain->At(x,z,run.tipAllowance,half,station,y)!=nullptr :
            plain ? Target(run.road,x,z,&y,run.tipAllowance,half) : Target(run,x,z,&y);
        if (!ok) return std::numeric_limits<double>::infinity();
        return e.y+arm*e.dy-y-(plain ? run.workingOffset : 0);
    };
    const int parts=std::max(2,int(std::ceil(half/.25)))*2;
    double best=std::min(double(err.centre),CrownGap(run,e)), at=0;
    if (err.plus<best) { best=err.plus; at=half; }
    if (err.minus<best) { best=err.minus; at=-half; }
    for (int i=1;i<parts;++i) {
        const double arm=-half+e.width*i/parts, gap=over(arm);
        if (gap<best) { best=gap; at=arm; }
    }
    // Close in on a fold between two samples.
    double a=std::max(-half,at-e.width/parts), b=std::min(half,at+e.width/parts);
    for (int i=0;i<12;++i) {
        const double p=a+(b-a)*.382, q=a+(b-a)*.618, gp=over(p), gq=over(q);
        best=std::min({best,gp,gq});
        if (gp<gq) b=q; else a=p;
    }
    return best;
}
inline double CrownRaise(const Run& run, const Edge& e, const Errors& err) { return LineOver(run,e,err).centre; }
// The stage being tracked under the blade. The arms of a fork can differ.
inline bool RoughUnder(const Run& run, const Edge& e) {
    const auto* road=CentreLocation(run,e).road;
    return road ? road->rough : run.road.rough;
}
inline bool Sample(const Run& run, const Edge& e, float offset, Errors* out) {
    if (!out) return false;
    offset += float(run.workingOffset);
    if (const auto& s=run.slope; s.grid) {
        Errors result;
        int side=s.side, direction=s.direction;
        if (!std::isfinite(offset) || !SlopeBlade(run,*s.grid,s.settings,e,side,direction,result)) return false;
        *out={result.plus-offset,result.minus-offset,result.centre-offset};
        return true;
    }
    if (!run.chain && !run.fork && !run.pad && !run.directPad) return Sample(run.road,e,offset,out,run.tipAllowance);
    if (!Valid(e) || !std::isfinite(offset)) return false;
    junction::Fork::Blade blade;
    const float arm = e.width/2;
    if (run.chain) {
        if (!run.chain->SampleBlade(e,run.tipAllowance,blade)) return false;
    } else if (run.directPad) {
        const auto& pad=*run.directPad;
        const double dx=arm*e.dx, dz=arm*e.dz;
        if (!pad.Height(e.x,e.z,&blade.centre) || !pad.Height(e.x+dx,e.z+dz,&blade.plus) ||
            !pad.Height(e.x-dx,e.z-dz,&blade.minus) || !pad.Continuous(e.x-dx,e.z-dz,2*dx,2*dz)) return false;
    } else if (run.pad) {
        if (!run.pad->SampleBlade(e.x,e.z,arm*e.dx,arm*e.dz,&blade,run.tipAllowance,arm)) return false;
    } else if (!run.fork->SampleBlade(e.x,e.z,arm*e.dx,arm*e.dz,&blade,run.tipAllowance,arm)) return false;
    Errors r{float(e.y+arm*e.dy)-float(blade.plus)-offset,
             float(e.y-arm*e.dy)-float(blade.minus)-offset,
             float(e.y)-float(blade.centre)-offset};
    if (!std::isfinite(r.plus) || !std::isfinite(r.minus) || !std::isfinite(r.centre)) return false;
    *out = r;
    return true;
}

// How far the centre, or else the worse tip, sits outside the selected road, in metres. 0 when that is unknown
// or the road covers them all. A pad or a linked surface has no single edge to measure a tip from.
struct Outside { double centre=0, tip=0; };
inline Outside OutsideRoad(const Run& run, const Edge& e) {
    Outside out;
    if (run.directPad || !Valid(e)) return out;
    auto past=[&](double arm) {
        bank::Where w;
        if (!bank::Locate(run.road,e.x+arm*e.dx,e.z+arm*e.dz,&w)) return 0.;
        const double half=bank::HalfAt(run.road,w.s,2*run.road.halfWidth,w.off);
        const double margin=arm ? junction::Road::TipMargin(run.tipAllowance,std::abs(arm),half) : 0;
        const double end=run.road.roadEnd>0 ? run.road.roadEnd : run.road.total;
        const double beyond=run.road.closed ? 0 : std::max({0.,run.road.roadStart-w.s,w.s-end});
        const double off=std::hypot(std::max(0.,w.d-half-margin),beyond);
        return std::isfinite(off) ? off : 0.;
    };
    double y;
    if (!Target(run,e.x,e.z,&y)) out.centre=past(0);
    else if (!run.fork && !run.pad) out.tip=std::max(past(e.width*.5),past(-e.width*.5));
    return out;
}

// One loader-log line on why a blade does or doesn't sample: the edge as the game
// reports it, then the centre and each tip against the run's road (station, distance
// from the centreline, half width, allowed margin, end planes). For a fork or pad the
// geometry is against the linked road and the verdict is the whole-blade Sample.
inline std::string Explain(const Run& run, const Edge& e) {
    std::string out;
    auto add = [&](const char* fmt, auto... v) {
        char buf[256];
        const int n = std::snprintf(buf, sizeof buf, fmt, v...);
        if (n > 0) out.append(buf, size_t(std::min(n, int(sizeof buf) - 1)));
    };
    add("edge=(%.3f,%.3f,%.3f) dir=(%.3f,%.3f,%.3f) width=%.3f allowance=%.2f surface=%s",
        e.x, e.y, e.z, e.dx, e.dy, e.dz, e.width, run.tipAllowance,
        run.directPad ? "pad only" : run.pad ? "pad" : run.fork ? "fork" : "road");
    const bool simple = !run.fork && !run.pad;
    const double end = run.road.roadEnd > 0 ? run.road.roadEnd : run.road.total;
    if (!run.directPad) add(" road=%.2f..%.2f closed=%d", run.road.roadStart, end, int(run.road.closed));
    const char* names[] = {"centre", "plus", "minus"};
    const double arms[] = {0, e.width / 2., -e.width / 2.};
    for (int i = 0; i < 3; ++i) {
        const double x = e.x + arms[i] * e.dx, z = e.z + arms[i] * e.dz;
        if (run.directPad) {
            double y;
            add(" %s=(%.2f,%.2f) %s",names[i],x,z,Target(run,x,z,&y) ? "in" : "OUT");
            continue;
        }
        bank::Where w;
        if (!bank::Locate(run.road, x, z, &w)) { add(" %s=(%.2f,%.2f) unlocated", names[i], x, z); continue; }
        const double half = bank::HalfAt(run.road, w.s, 2 * run.road.halfWidth, w.off);
        const double margin = i ? junction::Road::TipMargin(run.tipAllowance, std::abs(arms[i]), half) : 0;
        const double along = (x - w.fx) * w.tx + (z - w.fz) * w.tz;
        double y = 0;
        const bool ok = i ? Target(run.road, x, z, &y, run.tipAllowance, std::abs(arms[i]))
                          : Target(run, x, z, &y);
        add(" %s=(%.2f,%.2f) s=%.2f d=%.2f half=%.2f margin=%.2f along=%.3f %s", names[i], x, z, w.s, w.d,
            half, margin, along, i && !simple ? "geometry" : ok ? "in" : "OUT");
    }
    {
        Errors r;
        add(" blade=%s", Sample(run, e, 0, &r) ? "in" : "OUT");
    }
    return out;
}
} // namespace trial
