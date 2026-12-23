// Optional, offline-only candidate definitions. Never extract files or read assets.
#pragma once
#include "vehicle_catalog.h"

namespace vehicle_archives {
using namespace calibration;
struct Archive {
    struct Member { size_t offset,size,raw; unsigned method,crc; };
    std::map<string,Member> members;
    std::ifstream stream;
    size_t start=0;
    string Bytes(size_t at,size_t n) {
        string data(n,'\0');
        if (!stream.seekg(at) || !stream.read(data.data(),n)) return {};
        return data;
    }
    static unsigned U(string_view s,size_t i,int n=2) {
        unsigned v=0;
        for (int k=0;k<n;++k) v|=unsigned(uint8_t(s[i+k]))<<(8*k);
        return v;
    }
    bool Open(const fs::path& path) {
        stream.open(path,std::ios::binary|std::ios::ate);
        const auto length=stream.tellg();
        if (length<22 || length>0x7fffffff) return false;
        const auto tail=Bytes(size_t(length)-22,22);
        if (tail.empty() || U(tail,0,4)!=0x06054b50 || U(tail,4,4) || U(tail,20) ||
            U(tail,8)!=U(tail,10) || U(tail,10)>4096) return false;
        start=U(tail,16,4);
        const size_t size=U(tail,12,4);
        if (!size || size>1024*1024 || start+size+22!=size_t(length)) return false;
        auto dir=Bytes(start,size);
        size_t p=0;
        for (unsigned i=0;i<U(tail,10);i++) {
            if (p+46>dir.size() || U(dir,p,4)!=0x02014b50 || U(dir,p+34)) return false;
            const auto n=U(dir,p+28);
            const size_t next=p+46+n+U(dir,p+30)+U(dir,p+32);
            if (next>dir.size() || !n || n>512) return false;
            auto name=dir.substr(p+46,n);
            if (name.starts_with('/') || name.find_first_of("\\:")!=name.npos ||
                name.find('\0')!=name.npos || name.starts_with("../") || name.find("/../")!=name.npos)
                return false;
            if (name.ends_with(".toml") || name.ends_with(".luau")) {
                Member m{U(dir,p+42,4),U(dir,p+20,4),U(dir,p+24,4),U(dir,p+10),U(dir,p+16,4)};
                if ((U(dir,p+8)&1) || m.offset+30>start || !members.emplace(name,m).second) return false;
            }
            p=next;
        }
        return p==dir.size();
    }
    string Read(const string& name) {
        auto it=members.find(name);
        if (it==members.end()) return {};
        auto [offset,size,raw,method,expected]=it->second;
        if (!size || size>131072 || !raw || raw>=65536 || (method!=0 && method!=8)) return {};
        auto header=Bytes(offset,30);
        if (header.empty() || U(header,0,4)!=0x04034b50 || (U(header,6)&1) ||
            U(header,8)!=method || U(header,26)!=name.size()) return {};
        const auto at=offset+30+name.size()+U(header,28);
        if (at+size>start || Bytes(offset+30,name.size())!=name) return {};
        auto data=Bytes(at,size);
        if (data.empty()) return {};
        if (method==8) {
            calibration_zip::Inflate decoder{reinterpret_cast<const uint8_t*>(data.data()),data.size()};
            decoder.limit=raw;
            if (!decoder.Run() || decoder.bad) return {};
            data=std::move(decoder.out);
        }
        if (data.size()!=raw) return {};
        uint32_t crc=~0u;
        for (unsigned char c:data) {
            crc^=c;
            for (int i=0;i<8;++i) crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
        }
        return ~crc==expected?data:string{};
    }
};

// Synthetic keys address entries in memory only. Never pass them to disk APIs.
inline vehicle_catalog::Index Candidates(const string& build,const fs::path& folder) {
    std::vector<string> dirs;
    std::map<string,std::pair<std::shared_ptr<Archive>,string>> packs;
    std::error_code ec;
    unsigned skipped=0,seen=0;
    if (!folder.is_absolute() || folder.native().starts_with(L"\\\\")) ++skipped;
    else for (fs::directory_iterator it(folder,ec),end;!ec && it!=end;it.increment(ec)) {
        if (_wcsicmp(it->path().extension().c_str(),L".zip")!=0) continue;
        if (++seen>128) {++skipped;break;}
        auto archive=std::make_shared<Archive>();
        if (!it->is_regular_file(ec) || it->is_symlink(ec) || !archive->Open(it->path())) {++skipped;continue;}
        for (const auto& [name,m]:archive->members) {
            if (name!="mod.toml" && !name.ends_with("/mod.toml")) continue;
            if (dirs.size()>=256) {++skipped;break;}
            dirs.push_back(std::to_string(dirs.size()));
            packs.emplace(dirs.back(),std::make_pair(archive,name.substr(0,name.size()-8)));
        }
    }
    auto result=vehicle_catalog::Scan(build,dirs,[&](const string& key) {
        const auto sep=key.find('/');
        const auto& [archive,prefix]=packs.at(key.substr(0,sep));
        return archive->Read(prefix+key.substr(sep+1));
    },nullptr,true);
    result.skipped+=skipped+unsigned(bool(ec));
    return result;
}
} // namespace vehicle_archives
