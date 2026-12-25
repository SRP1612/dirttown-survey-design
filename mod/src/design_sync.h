// Session-local Game stakes overlay. No files, game memory or network calls.
// Dirt Town supplies the actual stakes. The optional survey travels in the attachment.
#pragma once
#include "bank.h"
#include "roadpath.h"
#include "eg.h"
#include "volumes.h"
#include <array>
#include <cstring>
#include <iomanip>
#include <locale>
#include <set>
#include <sstream>
#include <string_view>

namespace design_sync {
using std::string;
using Overrides = std::map<uint64_t,double>;
constexpr size_t kMaxBytes = 512*1024;

inline uint64_t Digest(std::string_view bytes) {
    uint64_t h = 14695981039346656037ull;
    for (unsigned char b : bytes) h = (h ^ b) * 1099511628211ull;
    return h;
}
inline bool ValidCode(const string& code) {
    return code.size()==8 && code.find_first_not_of("0123456789")==string::npos;
}

// DTEG normalizes every missing sample to a quiet NaN. Include the origin and
// spacing so two grids with the same heights at different sites cannot match.
inline uint64_t GroundId(const eg::Grid& g) {
    if (!g.Valid()) return 0;
    uint64_t h = 14695981039346656037ull;
    auto mix = [&](uint64_t n) { h = (h ^ n) * 1099511628211ull; };
    mix(g.nx); mix(g.nz);
    for (double n : {g.x0,g.z0,g.cell}) mix(std::bit_cast<uint64_t>(n));
    bool any = false;
    for (float y : g.y) {
        const bool valid = std::isfinite(y);
        any |= valid;
        mix(valid ? std::bit_cast<uint32_t>(y) : 0x7fc00000u);
    }
    return any ? h : 0;
}
inline string Hex(uint64_t value) {
    char buf[17];
    snprintf(buf,sizeof buf,"%016llx",static_cast<unsigned long long>(value));
    return buf;
}

struct Layout {
    uint64_t signature = 0;
    std::array<std::set<uint32_t>,8> ids;
    std::array<uint64_t,8> stakes{}; // each colour's part of the signature
    bool Has(int area,uint32_t id) const { return area>=0 && area<8 && ids[area].contains(id); }
    bool Has(uint64_t key) const {
        const auto hi = key >> 32;
        return hi>=1 && hi<=8 && Has(int(hi)-1,uint32_t(key));
    }
};
// Ignore next-ID counters, terrain base and storage order. A reused ID with
// different geometry must not pick up a bank from an earlier revision.
inline Layout Identify(const std::vector<stake::Stick> (&groups)[8], unsigned roadMask) {
    Layout result;
    string bytes;
    auto append = [&](auto v) { bytes.append(reinterpret_cast<const char*>(&v),sizeof v); };
    for (int a=0; a<8; ++a) {
        if (groups[a].empty()) continue;
        if (groups[a].size()>256) return {};
        const size_t start=bytes.size();
        append(a); append((roadMask>>a)&1u); append(uint32_t(groups[a].size()));
        auto sorted = groups[a];
        std::sort(sorted.begin(),sorted.end(),[](const auto& x,const auto& y){return x.id<y.id;});
        for (const auto& p: sorted) {
            if (!p.id || !result.ids[a].insert(p.id).second) return {};
            append(p.id); append(p.x); append(p.z); append(p.mark);
        }
        result.stakes[a]=Digest(std::string_view(bytes).substr(start));
    }
    if (!bytes.empty()) result.signature = Digest(bytes);
    return result;
}

struct Design {
    bool curves=true, smooth=true;
    double radius=15, spacing=5, width=6, half=4, bank=0, maxBank=8, speed=0;
    double runoff=20, tangent=1, vertical=30, length=6, trim=0;
    double cut=2, fill=2, reach=15, tolerance=vol::Params{}.tolerance;
    double cell=vol::Params{}.cell, density=vol::Params{}.density;
    Overrides radii, banks, grades, verticals;
    bank::RoadWidths widths;
    loop::Set loops;
    roadpath::Set paths;

    // Strip stale undo keys and unrelated design-file settings before publication.
    void Filter(const Layout& layout) {
        for (auto* m : {&radii,&banks,&grades,&verticals})
            std::erase_if(*m,[&](const auto& v){return !layout.Has(v.first);});
        std::erase_if(widths,[&](const auto& v){
            const auto [a,i,j]=v.first;
            return !layout.Has(a,i) || !layout.Has(a,j);
        });
        for (int a=0;a<8;++a) {
            const auto& ids=layout.ids[a];
            if (ids.empty()) {
                loops.on[a]=false; loops.ids[a].clear(); paths.col[a]={};
            } else {
                std::vector<uint32_t> live(ids.begin(),ids.end());
                loop::Prune(loops,a,live);
                roadpath::Prune(paths,a,live);
            }
        }
    }

    bool Matches(const Layout& layout) const {
        for (const auto* m : {&radii,&banks,&grades,&verticals})
            for (const auto& [key,value]:*m) if (!layout.Has(key)) return false;
        for (const auto& [key,value]:widths) {
            const auto [a,i,j]=key;
            if (!layout.Has(a,i) || !layout.Has(a,j)) return false;
        }
        for (int a=0;a<8;++a) {
            std::set<uint32_t> seen;
            auto unique = [&](uint32_t id){return layout.Has(a,id) && seen.insert(id).second;};
            for (auto id:loops.ids[a]) if (!unique(id)) return false;
            seen.clear();
            for (auto id:paths.col[a].unlinked) if (!unique(id)) return false;
            for (const auto& chain:paths.col[a].chains) {
                if (chain.ids.empty() || (chain.closed && chain.ids.size()<3)) return false;
                for (auto id:chain.ids) if (!unique(id)) return false;
                for (auto id:{chain.tieStartId,chain.tieEndId}) if (id && !layout.Has(a,id)) return false;
            }
        }
        return true;
    }
};

struct Snapshot {
    string code;
    uint64_t site=0, layout=0, revision=0;
    Design view;
    uint64_t geometry=0, ground=0;
};
inline string Settings(const Design& d) {
    std::ostringstream w;
    w.imbue(std::locale::classic());
    w << std::setprecision(17)
      << d.curves << ' ' << d.smooth << ' ' << d.radius << ' ' << d.spacing << ' ' << d.width << ' ' << d.half
      << ' ' << d.bank << ' ' << d.maxBank << ' ' << d.speed << ' ' << d.runoff << ' ' << d.tangent
      << ' ' << d.vertical << ' ' << d.length << ' ' << d.trim
      << ' ' << d.cut << ' ' << d.fill << ' ' << d.reach << ' ' << d.tolerance
      << ' ' << d.cell << ' ' << d.density << '\n';
    return w.str();
}
inline string RoadOverrides(const Design& d) {
    std::ostringstream w;
    w.imbue(std::locale::classic());
    w << std::setprecision(17);
    for (const auto* m:{&d.radii,&d.banks,&d.grades,&d.verticals}) {
        w << m->size() << '\n';
        for (const auto& [k,v]:*m) w << k << ' ' << v << '\n';
    }
    w << d.widths.size() << '\n';
    for (const auto& [k,v]:d.widths) {
        const auto [a,i,j]=k;
        w << a << ' ' << i << ' ' << j << ' ' << v.total;
        if (v.shift != 0) w << ' ' << v.shift; // left out for an even width, so earlier versions still read it
        w << '\n';
    }
    w << loop::Write(d.loops) << "paths\n" << roadpath::Write(d.paths);
    return w.str();
}
// Identify one colour's road or pad across sharing sessions. Only its stakes and
// the inputs that shape it count. Leave out other colours, the sharing code and
// revision, the original survey, the tolerance and the measuring grid.
inline uint64_t ElementId(const Layout& layout, const Design& view, int area, bool pad) {
    if (area<0 || area>=8 || !layout.stakes[area]) return 0;
    Design d;
    if (!pad) {
        d=view;
        d.trim=0;
        d.tolerance=Design{}.tolerance; d.cell=Design{}.cell; d.density=Design{}.density;
        Layout own;
        own.ids[area]=layout.ids[area];
        d.Filter(own);
    } else d.trim=view.trim;
    d.cut=view.cut; d.fill=view.fill; d.reach=view.reach;
    return Digest((pad ? "SD-PAD-1\n" : "SD-ROAD-1\n")+Hex(layout.stakes[area])+'\n'+Settings(d)+RoadOverrides(d));
}
inline string Encode(const Snapshot& s) {
    std::ostringstream w;
    w.imbue(std::locale::classic());
    w << "SD-SYNC-2 " << s.code << ' ' << s.site << ' ' << s.layout << ' ' << s.revision
      << ' ' << s.geometry << ' ' << s.ground << '\n';
    string body=w.str()+Settings(s.view)+RoadOverrides(s.view);
    return body+"end "+std::to_string(Digest(body))+"\n";
}

inline bool Decode(const string& bytes,Snapshot& out) {
    if (bytes.size()>kMaxBytes) return false;
    const auto end=bytes.rfind("\nend ");
    if (end==string::npos || bytes.substr(end+1)!="end "+std::to_string(Digest(std::string_view(bytes).substr(0,end+1)))+"\n") return false;
    Snapshot s;
    auto& d=s.view;
    std::istringstream r(bytes);
    r.imbue(std::locale::classic());
    string magic;
    if (!(r>>magic>>s.code>>s.site>>s.layout>>s.revision>>s.geometry>>s.ground) || magic!="SD-SYNC-2" ||
        !ValidCode(s.code) || !s.site || !s.layout || !s.revision || !s.geometry) return false;
    auto number=[&](double& n,double lo,double hi){return (r>>n) && std::isfinite(n) && n>=lo && n<=hi;};
    if (!(r>>d.curves>>d.smooth) || !number(d.radius,2,1000) || !number(d.spacing,1,100) ||
        !number(d.width,.01,25) || !number(d.half,.5,50) || !number(d.bank,0,100) ||
        !number(d.maxBank,0,100) || !number(d.speed,0,200) || !number(d.runoff,0,500) ||
        !number(d.tangent,0,1) || !number(d.vertical,0,200) || !number(d.length,0,30) ||
        !number(d.trim,0,1000) || (d.trim>0 && d.trim<2) ||
        !number(d.cut,0,20) || !number(d.fill,0,20) || !number(d.reach,0,100) ||
        !number(d.tolerance,.01,.5) || !number(d.cell,.1,10) || !number(d.density,0,20)) return false;
    size_t n;
    auto overrides=[&](Overrides& m,double lo,double hi){
        if (!(r>>n) || n>2048) return false;
        for (size_t i=0;i<n;++i) {
            uint64_t key; double value;
            if (!(r>>key) || !number(value,lo,hi) || !m.emplace(key,value).second) return false;
        }
        return true;
    };
    if (!overrides(d.radii,.001,10000) || !overrides(d.banks,0,100) || !overrides(d.grades,0,30) ||
        !overrides(d.verticals,0,200) || !(r>>n) || n>4096) return false;
    for (size_t k=0;k<n;++k) {
        int a; uint32_t i,j; double width, shift=0;
        if (!(r>>a>>i>>j) || !number(width,.01,25)) return false;
        if (r.peek()==' ' && (i>=j || !number(shift,-12.5,12.5) || shift==0)) return false;
        const bank::Width sides{width,shift};
        if (!bank::ValidSides(sides) || !d.widths.emplace(bank::RoadWidthKey(a,i,j),sides).second) return false;
    }
    if (r.get()!='\n') return false;
    const size_t start=size_t(r.tellg()), paths=bytes.find("paths\n",start);
    if (paths==string::npos || paths-start>32768 || paths+6>end+1 || end+1-(paths+6)>131072) return false;
    // Each topology row has at most one colour's 256 IDs. In particular,
    // bound the legacy reader's duplicate checks before parsing unlinked IDs.
    for (size_t pos=start; pos<=end;) {
        const size_t nl=bytes.find('\n',pos);
        if (nl==string::npos || nl-pos>4096) return false;
        pos=nl+1;
    }
    d.loops=loop::Read(bytes.substr(start,paths-start));
    d.paths=roadpath::Read(bytes.substr(paths+6,end+1-(paths+6)));
    // The legacy topology readers skip unknown rows. Accept canonical snapshots only.
    if (Encode(s)!=bytes) return false;
    out=std::move(s);
    return true;
}

// A small design-only attachment is the ordinary text snapshot. An optional
// survey follows a length-delimited snapshot in the same file. The snapshot
// authenticates neither the sender nor the session. Its ground ID checks the
// grid dimensions, spacing, origin and samples before use.
constexpr std::string_view kBundle = "SD-SURVEY-1\n";
constexpr size_t kMaxAttachment = kMaxBytes + 64 + size_t(eg::kMaxDim)*eg::kMaxDim*sizeof(float);
inline string Attachment(const Snapshot& s, const eg::Grid* survey) {
    const string text = Encode(s);
    if (text.size()>kMaxBytes) return {};
    if (!survey) return s.ground ? string{} : text;
    if (!survey->Valid() || !s.ground) return {};
    string data(kBundle);
    auto put = [&](auto value) { data.append(reinterpret_cast<const char*>(&value),sizeof value); };
    put(uint32_t(text.size()));
    data += text;
    put(survey->x0); put(survey->z0); put(survey->cell);
    put(uint32_t(survey->nx)); put(uint32_t(survey->nz));
    data.append(reinterpret_cast<const char*>(survey->y.data()),survey->y.size()*sizeof(float));
    return data;
}
inline bool ReadAttachment(std::string_view bytes, Snapshot& out, eg::Grid& survey) {
    if (bytes.size()>kMaxAttachment) return false;
    Snapshot snap;
    eg::Grid g;
    if (!bytes.starts_with(kBundle)) {
        if (bytes.size()>kMaxBytes || !Decode(string(bytes),snap) || snap.ground) return false;
    } else {
        bytes.remove_prefix(kBundle.size());
        auto get = [&](auto& value) {
            if (bytes.size()<sizeof value) return false;
            std::memcpy(&value,bytes.data(),sizeof value);
            bytes.remove_prefix(sizeof value);
            return true;
        };
        uint32_t size,nx,nz;
        if (!get(size) || size>kMaxBytes || size>bytes.size() ||
            !Decode(string(bytes.substr(0,size)),snap) || !snap.ground) return false;
        bytes.remove_prefix(size);
        if (!get(g.x0) || !get(g.z0) || !get(g.cell) || !get(nx) || !get(nz) ||
            nx<2 || nz<2 || nx>eg::kMaxDim || nz>eg::kMaxDim ||
            bytes.size()!=size_t(nx)*nz*sizeof(float)) return false;
        g.nx=int(nx); g.nz=int(nz);
        g.y.resize(size_t(nx)*nz);
        std::memcpy(g.y.data(),bytes.data(),bytes.size());
        if (GroundId(g)!=snap.ground) return false;
    }
    out=std::move(snap);
    survey=std::move(g);
    return true;
}
} // namespace design_sync
