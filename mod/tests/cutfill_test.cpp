// cutfill_test.cpp - the cut / fill colours (src/cutfill.h): on-grade band, sign, shade depth, the ground cache
#include "../src/cutfill.h"
#include <cstdio>

static int g_fail = 0;
static void True(const char* what, bool c) { if (!c) g_fail++; printf("%s %s\n", c ? "ok  " : "FAIL", what); }
static bool Same(cutfill::Rgb a, cutfill::Rgb b) { return a.r == b.r && a.g == b.g && a.b == b.b; }
static bool Red(cutfill::Rgb c) { return c.r > c.g && c.r > c.b; }
static bool Blue(cutfill::Rgb c) { return c.b > c.r && c.b > c.g; }
static bool Green(cutfill::Rgb c) { return c.g > c.r && c.g > c.b; }

int main() {
    using namespace cutfill;
    // the on-grade band: |dy| < 0.03 m, either side, is green; 0.03 itself is not
    True("0 is on grade (green)", Same(Colour(0), kGrade) && Green(Colour(0)) && Side(0) == 0);
    True("+0.029 on grade", Side(0.029) == 0 && Same(Colour(0.029), kGrade));
    True("-0.029 on grade", Side(-0.029) == 0 && Same(Colour(-0.029), kGrade));
    True("+0.03 is cut", Side(0.03) == 1 && Red(Colour(0.03)));
    True("-0.03 is fill", Side(-0.03) == -1 && Blue(Colour(-0.03)));
    True("tolerance is the game's grid_tol / grid_full", kOnGrade == 0.03 && kFull == 0.3);

    // the sign as the stakes / slip: dy = ground - design, ground above the design = CUT (red)
    const double ground = 101.2, design = 101.0;
    True("ground above design: cut, red", Side(ground - design) == 1 && Red(Colour(ground - design)));
    True("ground below design: fill, blue", Side(design - ground) == -1 && Blue(Colour(design - ground)));

    // shades: light just past the band, deeper with depth, full at kFull and the same past it
    True("cut light at the band edge", Same(Colour(0.03), kCutLight));
    True("fill light at the band edge", Same(Colour(-0.03), kFillLight));
    True("cut full at 0.3", Same(Colour(0.3), kCutFull));
    True("fill full at -0.3", Same(Colour(-0.3), kFillFull));
    True("cut saturates (5 m = 0.3 m)", Same(Colour(5), kCutFull) && Depth(5) == 1);
    True("fill saturates (-50 m = -0.3 m)", Same(Colour(-50), kFillFull) && Depth(-50) == 1);
    True("depth 0 at the band edge, 0.5 halfway", Depth(0.03) == 0 && std::fabs(Depth(0.165) - 0.5) < 1e-12);
    {   // deeper = darker, every step
        bool cutDarker = true, fillDarker = true;
        for (double d = 0.04; d <= 0.3; d += 0.01) {
            const Rgb a = Colour(d - 0.01), b = Colour(d), c = Colour(-(d - 0.01)), e = Colour(-d);
            if (int(b.r) + b.g + b.b > int(a.r) + a.g + a.b) cutDarker = false;
            if (int(e.r) + e.g + e.b > int(c.r) + c.g + c.b) fillDarker = false;
            if (!Red(b)) cutDarker = false;
            if (!Blue(e)) fillDarker = false;
        }
        True("cut shades darken with depth and stay red", cutDarker);
        True("fill shades darken with depth and stay blue", fillDarker);
    }
    True("no ground: grey, not green", Same(Colour(NAN), kUnknown) && !Green(Colour(NAN)) && Side(NAN) == 0);
    True("infinite: grey", Same(Colour(INFINITY), kUnknown));

    {   // the ground cache: one read per spot while fresh, read again once old, NaN where there is no ground
        GroundCache gc; int reads = 0; float h = 10;
        auto rd = [&](float x, float, float* y) { reads++; if (x > 1000) return false; *y = h; return true; };
        True("first read", gc.At(1.0, 2.0, 0, rd) == 10 && reads == 1);
        True("same spot, fresh: no read", gc.At(1.0, 2.0, 100, rd) == 10 && reads == 1);
        True("within 0.05 m: the same spot", gc.At(1.04, 1.96, 100, rd) == 10 && reads == 1);
        True("0.1 m away: another spot", gc.At(1.1, 2.0, 100, rd) == 10 && reads == 2);
        h = 9;
        True("old (250 ms): read again", gc.At(1.0, 2.0, 250, rd) == 9 && reads == 3);
        True("negative x / z keys apart", gc.At(-1.0, 2.0, 250, rd) == 9 && gc.At(1.0, -2.0, 250, rd) == 9 && reads == 5);
        True("no ground: NaN", std::isnan(gc.At(2000, 0, 250, rd)) && reads == 6);
        True("no ground cached too", std::isnan(gc.At(2000, 0, 260, rd)) && reads == 6);
        True("clock back (a new session): read again", gc.At(1.0, 2.0, 10, rd) == 9 && reads == 7);
        gc.cap = 8; gc.Clear();
        for (int i = 0; i < 20; i++) gc.At(i, 0, 0, rd);
        True("cap: starts over, never past it", gc.Size() <= 8);
        True("NaN position: no read", std::isnan(gc.At(NAN, 0, 0, rd)));
    }
    {   // Near-depth strips share two corners between neighbours. The sample
        // stream must keep the same heights through slot collisions and expiry.
        struct P { double x, z, y; };
        GroundCache cache;
        int reads = 0;
        float level = 10;
        auto read = [&](float x, float, float* y) { ++reads; *y = level + x; return true; };
        auto strip = [&](uint64_t now) {
            bool same = true;
            Strips(P{0,0,10}, P{8,0,10}, P{0,1,10}, P{8,1,10}, [&](P a, P b, P c, P d, P sample) {
                for (const P& p : {a, b, c, d, sample}) {
                    const double ground = cache.At(p.x, p.z, now, read);
                    same &= ground == level + p.x && Drape(p.y, ground) == level + p.x + kDrapeLift;
                }
            }, 2);
            return same;
        };
        True("16 strips: 80 corner and centre queries need 50 terrain reads", strip(0) && reads == 50 && cache.Size() == 50);
        True("repeat ribbon within refresh interval needs no terrain reads", strip(249) && reads == 50);
        level = 11;
        True("ribbon reflects a terrain edit at expiry", strip(250) && reads == 100);

        cache.Clear();
        cache.cap = 2;
        const uint64_t now = 500;
        const double saved = cache.At(0, 0, now, read);
        cache.At(6.4, 0, now, read); // Quantized x = 64 shares the recent slot for x = 0.
        level = 12;
        True("recent slot collision still finds the original quantized sample", cache.At(.04, 0, now, read) == saved);
        cache.At(1, 0, now, read); // The full map resets both tiers.
        True("capacity eviction invalidates the recent entry", cache.At(0, 0, now, read) == level);
        level = 13;
        cache.Clear();
        True("explicit clear invalidates the recent entry", cache.At(0, 0, now, read) == level);
    }
    {   // 8 m road with untouched shoulders. Only the middle 6 m are graded.
        struct P {double x,z,y;};
        GroundCache gc;
        auto row=[&](uint64_t now,float centre,int red,int green,int blue) {
            int r=0,g=0,b=0;
            Strips(P{-4,0,10},P{4,0,10},P{-4,1,10},P{4,1,10},[&](P,P,P,P,P sample) {
                const auto y=gc.At(sample.x,sample.z,now,[&](float x,float,float* v) {
                    *v=std::abs(x)>3 ? 10.6f : centre; return true;
                });
                auto c=Colour(y-sample.y);
                r+=Red(c); g+=Green(c); b+=Blue(c);
            });
            return r==red && g==green && b==blue;
        };
        True("all cut before first pass",row(0,10.6f,8,0,0));
        True("worked lane turns green without changing design",row(250,10,2,6,0));
        True("overcut turns blue with shoulders still red",row(500,9.8f,2,0,6));
    }
    {   // the depth view's ribbon: on top of a cut, at design height over a fill
        True("cut: on the ground", Drape(10, 10.5) == 10.5 + kDrapeLift);
        True("fill: at design height", Drape(10, 9.5) == 10);
        True("on grade: just clear of the ground", Drape(10, 10) == 10 + kDrapeLift);
        True("no ground: at design height", Drape(10, NAN) == 10);
        struct P {double x,y,z;};
        const P q[4]={{0,0,-1},{2,0,-1},{2,0,1},{0,0,1}}; P out[5];
        const double ahead[4]={1,1,1,1}, behind[4]={-1,-1,-1,-1}, half[4]={-1,-1,1,1}, corner[4]={-1,1,1,1};
        True("all ahead: unchanged", ClipNear(q,ahead,0.0,out)==4 && out[2].x==2 && out[2].z==1);
        True("all behind: nothing", ClipNear(q,behind,0.0,out)==0);
        True("half behind: cut across", ClipNear(q,half,0.0,out)==4 && out[0].x==2 && out[0].z==0);
        True("one corner behind: five points", ClipNear(q,corner,0.0,out)==5);
        const double bent[4]={1,-1,1,-1};
        True("bent quad: refused, not overrun", ClipNear(q,bent,0.0,out)==0);
        // Every mix of corners ahead of, behind and exactly on the plane. The visible area is known from the triangles.
        auto area=[](const P* p, int n) {
            double sum=0; for (int i=0;i<n;++i) sum+=p[i].x*p[(i+1)%n].z-p[(i+1)%n].x*p[i].z; return std::fabs(sum)/2;
        };
        const double level[3]={-0.7,0,1.3};
        bool bounded=true, ahead0=true, whole=true, apart=true; int bentCases=0;
        for (int mix=0; mix<81; ++mix) {
            double d[4]; for (int i=0, m=mix; i<4; ++i, m/=3) d[i]=level[m%3];
            double got=0; int pieces=0; bool touching=false;
            ClipQuad(q,d,0.0,[&](const P* p, int n) {
                ++pieces; bounded&=n>=3 && n<=kClipMax; got+=area(p,n);
                for (int i=0;i<n;++i) {
                    ahead0&=std::isfinite(p[i].x) && std::isfinite(p[i].z);
                    touching|=std::fabs(p[i].x-p[i].z-1)<1e-9;   // on the line between corners 0 and 2
                }
            });
            const bool v[4]={d[0]>0,d[1]>0,d[2]>0,d[3]>0};
            if (v[0]!=v[2] || v[1]!=v[3] || v[0]==v[1]) {
                whole&=(got>0)==(v[0]||v[1]||v[2]||v[3]) && pieces<=1;
                continue;
            }
            ++bentCases;
            double want=0;                                        // each triangle has area 2
            auto part=[](double a, double b) { return a/(a-b); };
            if (v[0]) for (int k : {1,3}) want+=2*(1-part(d[k],d[0])*part(d[k],d[2]));
            else for (int k : {1,3}) want+=2*part(d[k],d[0])*part(d[k],d[2]);
            whole&=std::fabs(got-want)<1e-9 && pieces==2;
            if (!v[0]) apart&=!touching || d[0]==0 || d[2]==0;    // two separate corners, nothing drawn between them
        }
        True("clip: at most five finite points",bounded && ahead0);
        True("clip: visible area exact on bent quads",whole && bentCases==8);
        True("clip: opposite corners stay apart",apart);
        int cells=0; auto count=[&](P,P,P,P,P) { cells++; };
        Strips(P{-3,0,0},P{3,0,0},P{-3,0,1},P{3,0,1},count); True("6 m road: six strips",cells==6);
        cells=0; Strips(P{-3,0,0},P{3,0,0},P{-3,0,1},P{3,0,1},count,2); True("split near you: twelve",cells==12);
    }
    printf(g_fail ? "%d FAILED\n" : "all passed\n", g_fail);
    return g_fail ? 1 : 0;
}
