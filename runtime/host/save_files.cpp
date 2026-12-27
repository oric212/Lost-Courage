#include "host/save_files.h"
#include "host/local_time.h"
#include "host/utf8.h"
#include "services/whole_file.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <cctype>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <system_error>

namespace fs=std::filesystem;
namespace save_files {
namespace {
using Bytes=std::vector<std::uint8_t>;using View=std::span<const std::uint8_t>;
constexpr std::uint16_t exists=0x8000,folder_bit=0x20,file_bit=0x10;
constexpr std::size_t save_size=0x4000,entry_size=512,largest_file=64u<<20;

[[noreturn]] void bad(const std::string& why) {throw std::runtime_error(why);}
View part(View from,std::size_t at,std::size_t size) {
    if(at>from.size() || size>from.size()-at)bad("The file is damaged: it ends too early.");
    return from.subspan(at,size);
}
std::uint32_t u32(View from,std::size_t at) {const auto p=part(from,at,4);return p[0]|p[1]<<8|p[2]<<16|std::uint32_t(p[3])<<24;}
std::uint16_t u16(View from,std::size_t at) {const auto p=part(from,at,2);return std::uint16_t(p[0]|p[1]<<8);}
Stamp stamp(View from,std::size_t at) {const auto p=part(from,at,8);Stamp s;std::copy(p.begin(),p.end(),s.begin());return s;}
std::string text(View from,std::size_t at,std::size_t size) {
    const auto p=part(from,at,size);const auto end=std::find(p.begin(),p.end(),0);return std::string(p.begin(),end);
}
// Names become names of files on this computer.
void checkName(const std::string& name) {
    const bool good=!name.empty() && name!="." && name!=".." && name!="entries.txt" && name.find_first_of("/\\:*?\"<>|")==std::string::npos
        && std::all_of(name.begin(),name.end(),[](unsigned char c){return c>=0x20 && c<0x7F;});
    if(!good)bad("The file is damaged: a name in it is not possible.");
}

// Unpacks deflate data (RFC 1951) in a zlib wrapper (RFC 1950) to exactly `size` bytes.
class Inflate {
public:
    static Bytes run(View in,std::size_t size) {
        if(in.size()<6 || (in[0]&15)!=8 || (in[0]*256+in[1])%31 || (in[1]&32))bad("The file is damaged: it does not unpack.");
        Inflate i(in.subspan(2,in.size()-6),size);i.all();
        if(i.out_.size()!=size)bad("The file is damaged: it unpacks to another size.");
        std::uint32_t a=1,b=0;for(const auto x:i.out_) {a=(a+x)%65521;b=(b+a)%65521;}
        const auto t=in.last(4);
        if((b<<16|a)!=(std::uint32_t(t[0])<<24|t[1]<<16|t[2]<<8|t[3]))bad("The file is damaged: its checksum is wrong.");
        return std::move(i.out_);
    }
private:
    struct Codes {std::array<unsigned,16> count{};std::vector<unsigned> symbols;};
    View in_;std::size_t size_,at_=0;unsigned bit_=0;Bytes out_;
    Inflate(View in,std::size_t size):in_(in),size_(size) {}
    unsigned bits(unsigned n) {
        unsigned v=0;
        for(unsigned i=0;i<n;++i) {
            if(at_>=in_.size())bad("The file is damaged: it does not unpack.");
            v|=unsigned(in_[at_]>>bit_&1)<<i;
            if(++bit_==8) {bit_=0;++at_;}
        }
        return v;
    }
    static Codes codes(std::span<const unsigned> lengths) {
        Codes c;for(const auto l:lengths)if(l)++c.count[l];
        for(unsigned l=1;l<16;++l)for(unsigned n=0;n<lengths.size();++n)if(lengths[n]==l)c.symbols.push_back(n);
        return c;
    }
    unsigned symbol(const Codes& c) {
        unsigned code=0,first=0,index=0;
        for(unsigned l=1;l<16;++l) {
            code|=bits(1);
            if(code<first+c.count[l])return c.symbols[index+code-first];
            index+=c.count[l];first=(first+c.count[l])<<1;code<<=1;
        }
        bad("The file is damaged: it does not unpack.");
    }
    void put(std::uint8_t b) {if(out_.size()>=size_)bad("The file is damaged: it unpacks to another size.");out_.push_back(b);}
    void block(const Codes& literals,const Codes& distances) {
        static constexpr unsigned base[]{3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        static constexpr unsigned extra[]{0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        for(;;) {
            const unsigned s=symbol(literals);
            if(s<256) {put(std::uint8_t(s));continue;}
            if(s==256)return;
            if(s>285)bad("The file is damaged: it does not unpack.");
            const unsigned length=base[s-257]+bits(extra[s-257]),d=symbol(distances);
            if(d>29)bad("The file is damaged: it does not unpack.");
            const unsigned more=d<2?0:d/2-1,back=(d<2?d+1:((2+(d&1))<<more)+1)+bits(more);
            if(back>out_.size())bad("The file is damaged: it does not unpack.");
            for(unsigned i=0;i<length;++i)put(out_[out_.size()-back]);
        }
    }
    void all() {
        for(bool last=false;!last;) {
            last=bits(1);
            const unsigned kind=bits(2);
            if(kind==0) {
                if(bit_) {bit_=0;++at_;}
                const unsigned n=u16(in_,at_);const auto data=part(in_,at_+4,n);
                if((n^u16(in_,at_+2))!=0xFFFF)bad("The file is damaged: it does not unpack.");
                for(const auto b:data)put(b);
                at_+=4+n;
            } else if(kind==1) {
                std::vector<unsigned> l(288,8);std::fill(l.begin()+144,l.begin()+256,9);std::fill(l.begin()+256,l.begin()+280,7);
                const std::vector<unsigned> d(30,5);block(codes(l),codes(d));
            } else if(kind==2) {
                static constexpr unsigned order[]{16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
                const unsigned nl=bits(5)+257,nd=bits(5)+1,nc=bits(4)+4;
                std::vector<unsigned> short_codes(19,0);for(unsigned i=0;i<nc;++i)short_codes[order[i]]=bits(3);
                const auto c=codes(short_codes);std::vector<unsigned> l;
                while(l.size()<nl+nd) {
                    const unsigned s=symbol(c);
                    if(s<16) {l.push_back(s);continue;}
                    if(s==16 && l.empty())bad("The file is damaged: it does not unpack.");
                    const unsigned value=s==16?l.back():0,times=s==16?3+bits(2):s==17?3+bits(3):11+bits(7);
                    l.insert(l.end(),times,value);
                }
                if(l.size()!=nl+nd)bad("The file is damaged: it does not unpack.");
                block(codes(std::span(l).first(nl)),codes(std::span(l).subspan(nl)));
            } else bad("The file is damaged: it does not unpack.");
        }
    }
};

// CodeBreaker: a header, then the files, packed with zlib and scrambled with RC4 from this fixed permutation (mymc's notes).
constexpr std::string_view rc4_start=
    "5f1f856f31aa3b1821b9ce1c074c9cb481b8ef9859aef926e380a3292d7351627c6446f4341af6e1ba3a0d82790a5c1671498eac8c9f351945943f560c91000b"
    "d7b0dd3966a176521357f3bb4ee5dcf06584b2d6df153c631d8914bdd236feb1ca8ba4c69e674737426d6a039270057d962f4090c4f13e3d01f7681ec3fc72b5"
    "54cfe741e44d835512220978fadea7060823bf0fccc19761c54ae6a011c2ea740287d5d19db77e386053958d2577105e9b7fd86edaa22e204fcd8fcbbe5ae0ed"
    "2c9ad4e2afd0a9e8ad7abca8f2eeebf5a69928246c2b755df8d38617fbc07bb358dbc74bff0450e98869c92aabfd5b1b8ad9ec27440e33c86b933248b63043a5";
Save readCbs(View data) {
    const std::size_t header=u32(data,8);
    if(header<124 || header>data.size())bad("The file is damaged: its header is not possible.");
    const std::size_t unpacked_size=u32(data,12),packed=u32(data,16);
    Save save;save.folder=text(data,20,32);save.created=stamp(data,52);save.modified=stamp(data,60);save.mode=std::uint16_t(u32(data,76));
    const auto body=data.subspan(header);
    if((body.size()!=packed && body.size()+header!=packed) || unpacked_size>largest_file)bad("The file is damaged: its size is not what it says.");
    std::array<std::uint8_t,256> s;
    const auto digit=[](char c){return c<='9'?c-'0':c-'a'+10;};
    for(unsigned i=0;i<256;++i)s[i]=std::uint8_t(digit(rc4_start[i*2])<<4|digit(rc4_start[i*2+1]));
    Bytes plain(body.begin(),body.end());
    for(std::size_t n=0,j=0;n<plain.size();++n) {
        const std::size_t i=(n+1)&255;j=(j+s[i])&255;std::swap(s[i],s[j]);plain[n]^=s[(s[i]+s[j])&255];
    }
    const auto files=Inflate::run(plain,unpacked_size);const View view(files);
    for(std::size_t at=0;at<view.size();) {
        const std::size_t size=u32(view,at+16);
        File f;f.created=stamp(view,at);f.modified=stamp(view,at+8);f.mode=u16(view,at+20);f.name=text(view,at+32,32);
        const auto content=part(view,at+64,size);f.data.assign(content.begin(),content.end());
        save.files.push_back(std::move(f));at+=64+size;
    }
    return save;
}

// A folder entry of a card, which a .psu has too: mode, length, created, first cluster, modified, name.
struct Entry {std::uint16_t mode;std::uint32_t length,cluster;Stamp created,modified;std::string name;};
Entry entry(View from,std::size_t at) {
    return {u16(from,at),u32(from,at+4),u32(from,at+16),stamp(from,at+8),stamp(from,at+24),text(from,at+0x40,32)};
}
File fileOf(const Entry& e,View content) {return {e.name,e.mode,e.created,e.modified,Bytes(content.begin(),content.end())};}

Save readPsu(View data) {
    const auto top=entry(data,0);
    Save save{top.name,top.mode,top.created,top.modified,{}};
    if(top.length<2 || top.length>1000)bad("The file is damaged: its number of files is not possible.");
    std::size_t at=entry_size*3; // The folder, "." and "..".
    for(std::uint32_t n=2;n<top.length;++n) {
        const auto e=entry(data,at);
        if(!(e.mode&file_bit))bad("The file is damaged: a save holds files only.");
        save.files.push_back(fileOf(e,part(data,at+entry_size,e.length)));
        at+=entry_size+(std::size_t(e.length)+1023)/1024*1024;
    }
    return save;
}

// A card image: pages of 512 bytes, with or without 16 spare bytes each, in clusters; a table of links between the clusters.
class Image {
public:
    explicit Image(View data):data_(data) {
        page_=u16(data,0x28);per_=u16(data,0x2A);clusters_=u32(data,0x30);offset_=u32(data,0x34);root_=u32(data,0x3C);
        if((page_!=512 && page_!=1024) || (per_!=1 && per_!=2 && per_!=4 && per_!=8) || clusters_>(1u<<20))bad("The memory card file has an unknown layout.");
        const std::uint64_t pages=std::uint64_t(clusters_)*per_;
        if(data.size()==pages*(page_+page_/32))stride_=page_+page_/32;
        else if(data.size()==pages*page_)stride_=page_;
        else bad("The memory card file has the wrong size.");
        size_=page_*per_;
    }
    Save save(const std::string& name) const {
        const auto dot=folder(root_,1)[0];
        for(const auto& e:folder(root_,dot.length)) {
            if(!(e.mode&exists) || !(e.mode&folder_bit) || e.name!=name)continue;
            Save found{e.name,e.mode,e.created,e.modified,{}};
            const auto inside=folder(e.cluster,e.length);
            for(std::size_t n=2;n<inside.size();++n) {
                const auto& f=inside[n];
                if(!(f.mode&exists))continue;
                if(!(f.mode&file_bit))bad("The memory card file is damaged: a save holds files only.");
                found.files.push_back(fileOf(f,f.length?chain(f.cluster,f.length):Bytes()));
            }
            return found;
        }
        bad("No Budokai Tenkaichi 2 save (US version) is on that memory card.");
    }
private:
    View data_;std::size_t page_,per_,stride_,size_;std::uint32_t clusters_,offset_,root_;
    Bytes cluster(std::uint64_t n) const {
        if(n>=clusters_)bad("The memory card file is damaged.");
        Bytes out;
        for(std::size_t p=0;p<per_;++p) {const auto bytes=part(data_,(std::size_t(n)*per_+p)*stride_,page_);out.insert(out.end(),bytes.begin(),bytes.end());}
        return out;
    }
    std::uint32_t link(std::uint32_t n) const {
        const std::size_t each=size_/4,index=n/each;
        if(index/each>=32)bad("The memory card file is damaged.");
        const auto table=u32(cluster(u32(data_,0x50+index/each*4)),index%each*4);
        return u32(cluster(table),n%each*4);
    }
    Bytes chain(std::uint32_t n,std::size_t length) const {
        if(length>data_.size())bad("The memory card file is damaged.");
        Bytes out;
        while(out.size()<length) {
            const auto c=cluster(std::uint64_t(offset_)+n);out.insert(out.end(),c.begin(),c.end());
            const auto next=link(n);
            if(!(next&0x80000000u))bad("The memory card file is damaged.");
            n=next&0x7FFFFFFF;
            if(n==0x7FFFFFFF)break;
        }
        if(out.size()<length)bad("The memory card file is damaged.");
        out.resize(length);return out;
    }
    std::vector<Entry> folder(std::uint32_t first,std::uint32_t count) const {
        if(count>100000)bad("The memory card file is damaged.");
        const auto raw=chain(first,std::size_t(count)*entry_size);std::vector<Entry> found;
        for(std::uint32_t n=0;n<count;++n)found.push_back(entry(raw,std::size_t(n)*entry_size));
        return found;
    }
};

// What the game's own check needs (Mc_Checksum), both bytes of the sum right.
void check(const Save& save) {
    if(save.folder!=game_folder)bad("That is not a save of Budokai Tenkaichi 2, US version (it is \""+save.folder.substr(0,32)+"\").");
    std::set<std::string> names;const File* game=nullptr;
    for(const auto& f:save.files) {
        checkName(f.name);
        if(!names.insert(f.name).second)bad("The file is damaged: it holds a file twice.");
        if(f.name==game_folder)game=&f;
    }
    if(!game || game->data.size()!=save_size)bad("The save in that file is not complete.");
    std::uint32_t sum=0;
    for(std::size_t n=8;n<save_size;++n) sum+=n&1?game->data[n]<<8:game->data[n];
    sum&=0xFFFF;
    if(u32(game->data,0)!=sum>>8 || u32(game->data,4)!=(sum&0xFF))bad("The save in that file is damaged: its checksum is wrong.");
}

// An entry made without its mode (0, as in .cbs files) gets the usual one: other programs go by it.
void usualModes(Save& save) {
    if(!(save.mode&exists) || !(save.mode&folder_bit))save.mode=0x8427;
    for(auto& f:save.files)if(!(f.mode&exists) || !(f.mode&file_bit))f.mode=0x8497;
}

Bytes load(const fs::path& file) {
    std::error_code error;const auto size=fs::file_size(file,error);
    if(error || size>largest_file)bad(error?"The file cannot be read.":"The file is too large for a save.");
    std::ifstream in(file,std::ios::binary);
    Bytes data((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
    if(data.size()!=size)bad("The file cannot be read.");
    return data;
}
void store(const fs::path& file,View data) {if(const auto wrong=whole_file::write(file,data);!wrong.empty())bad(wrong);}
// What lies in a save's folder on this computer that is not the save's: this program's own files, and any whose name a card
// cannot have (a copy the player made, say).
bool notOfSave(const fs::path& path) {
    const auto name=utf8(path.filename());
    return name=="entries.txt" || path.extension()==whole_file::fresh || path.extension()==whole_file::backup || name.size()>31
        || !std::all_of(name.begin(),name.end(),[](unsigned char c){return c>=0x20 && c<0x7F;});
}
constexpr const char* aside=".bt2-old"; // The save that an import is replacing.
std::string hex(const Stamp& s) {std::string t;char b[3];for(const auto x:s) {std::snprintf(b,sizeof b,"%02x",x);t+=b;}return t;}
std::string line(const std::string& name,std::uint16_t mode,const Stamp& created,const Stamp& modified) {
    char m[5];std::snprintf(m,sizeof m,"%04x",unsigned(mode));return name+" "+m+" "+hex(created)+" "+hex(modified)+"\n";
}
// A name for now that no entry of `folder` has.
fs::path freshName(const fs::path& folder,const std::string& extension) {
    const std::tm now=localTime(std::time(nullptr));
    char t[64];std::strftime(t,sizeof t,"BT2 save %Y-%m-%d %H.%M.%S",&now);
    fs::path path=folder/(t+extension);
    for(unsigned n=2;fs::exists(path);++n)path=folder/(std::string(t)+" ("+std::to_string(n)+")"+extension);
    return path;
}
}

Save readBytes(View data) {
    Save save;
    if(data.size()>=28 && !std::memcmp(data.data(),"Sony PS2 Memory Card Format ",28))save=Image(data).save(game_folder);
    else if(data.size()>=4 && !std::memcmp(data.data(),"CFU\0",4))save=readCbs(data);
    else if(data.size()>=entry_size*3 && (u16(data,0)&(exists|folder_bit))==(exists|folder_bit) && text(data,entry_size+0x40,32)==".")save=readPsu(data);
    else bad("That is no save file this program reads (.ps2, .cbs or .psu).");
    usualModes(save);check(save);return save;
}
Save read(const fs::path& file) {return readBytes(load(file));}

namespace {
Save fromFolder(const fs::path& folder) {
    whole_file::finish();
    std::error_code error;
    if(!fs::is_directory(folder,error))bad("There is no save on the memory card yet.");
    Save save;save.folder=game_folder;save.mode=0x8427;
    for(const auto& e:fs::directory_iterator(folder)) {
        if(notOfSave(e.path()))continue;
        if(!e.is_regular_file())bad("The save on the memory card holds a folder, which a save cannot.");
        File f;f.name=utf8(e.path().filename());f.mode=0x8497;f.data=load(e.path());save.files.push_back(std::move(f));
    }
    // Modes and times; the card's order too, which entries.txt keeps.
    std::vector<std::string> order;std::ifstream in(folder/"entries.txt");
    for(std::string l;std::getline(in,l);) {
        std::istringstream words(l);std::string name,mode,created,modified;
        if(!(words>>name>>mode>>created>>modified) || mode.size()!=4 || created.size()!=16 || modified.size()!=16
           || (mode+created+modified).find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)continue;
        const auto to=[](const std::string& h) {Stamp s;for(unsigned n=0;n<8;++n)s[n]=std::uint8_t(std::stoul(h.substr(n*2,2),nullptr,16));return s;};
        const auto m=std::uint16_t(std::stoul(mode,nullptr,16));
        if(name==".") {save.mode=m;save.created=to(created);save.modified=to(modified);continue;}
        order.push_back(name);
        for(auto& f:save.files)if(f.name==name) {f.mode=m;f.created=to(created);f.modified=to(modified);}
    }
    usualModes(save);
    std::stable_sort(save.files.begin(),save.files.end(),[&](const File& a,const File& b) {
        return std::find(order.begin(),order.end(),a.name)<std::find(order.begin(),order.end(),b.name);
    });
    return save;
}
}
Save fromCard(const fs::path& card) {auto save=fromFolder(card/game_folder);check(save);return save;}

std::vector<std::uint8_t> toPsu(const Save& save) {
    Bytes out;
    const auto add=[&](const std::string& name,std::uint16_t mode,std::uint32_t length,const Stamp& created,const Stamp& modified) {
        const auto at=out.size();out.resize(at+entry_size);
        out[at]=std::uint8_t(mode);out[at+1]=std::uint8_t(mode>>8);
        for(unsigned n=0;n<4;++n)out[at+4+n]=std::uint8_t(length>>n*8);
        std::copy(created.begin(),created.end(),out.begin()+std::ptrdiff_t(at+8));std::copy(modified.begin(),modified.end(),out.begin()+std::ptrdiff_t(at+24));
        std::copy_n(name.begin(),std::min<std::size_t>(name.size(),31),out.begin()+std::ptrdiff_t(at+0x40));
    };
    add(save.folder,save.mode,std::uint32_t(save.files.size()+2),save.created,save.modified);
    add(".",save.mode,0,save.created,save.modified);add("..",save.mode,0,save.created,save.modified);
    for(const auto& f:save.files) {
        add(f.name,f.mode,std::uint32_t(f.data.size()),f.created,f.modified);
        // The content fills whole kilobytes.
        const auto at=out.size();out.insert(out.end(),f.data.begin(),f.data.end());out.resize(at+(f.data.size()+1023)/1024*1024);
    }
    return out;
}

std::string recover(const fs::path& card,const fs::path& backups) {
    const auto target=card/game_folder,old=card/(std::string(game_folder)+aside);
    whole_file::finish();
    std::error_code error;
    fs::remove_all(card/(std::string(game_folder)+whole_file::fresh),error);
    if(!fs::is_directory(old,error))return {};
    if(!fs::exists(target,error)) {fs::rename(old,target);return "The save is back in its place: an import had been cut short.";}
    // Both are there: the import was over but for this, or a game was begun since. The older one may be the only copy.
    fs::create_directories(backups);
    const auto file=freshName(backups," before import.psu");
    store(file,toPsu(fromFolder(old)));fs::remove_all(old,error);
    return "A save that an import had moved aside is now in "+utf8(file)+".";
}

fs::path importTo(const fs::path& card,const Save& save,const fs::path& backups) {
    check(save);recover(card,backups);
    const auto target=card/save.folder,fresh=card/(save.folder+whole_file::fresh);
    fs::remove_all(fresh);fs::create_directories(fresh);
    fs::path backup;
    try {
        std::string lines=line(".",save.mode,save.created,save.modified);
        for(const auto& f:save.files) {store(fresh/f.name,f.data);lines+=line(f.name,f.mode,f.created,f.modified);}
        store(fresh/"entries.txt",View(reinterpret_cast<const std::uint8_t*>(lines.data()),lines.size()));
        if(fs::exists(target)) {
            fs::create_directories(backups);
            const auto file=freshName(backups," before import.psu");
            store(file,toPsu(fromFolder(target)));backup=file;
            const auto old=card/(save.folder+aside);
            fs::rename(target,old);
            try {fs::rename(fresh,target);} catch(...) {fs::rename(old,target);throw;}
            std::error_code error;
            std::vector<fs::path> others; // What the backup does not have stays, but for our own.
            for(fs::directory_iterator it(old,error),end;!error && it!=end;it.increment(error))
                if(notOfSave(it->path()) && it->path().filename()!="entries.txt" && it->path().extension()!=whole_file::fresh)others.push_back(it->path());
            for(const auto& other:others)fs::rename(other,target/other.filename(),error);
            fs::remove_all(old,error);
        } else fs::rename(fresh,target);
    } catch(...) {std::error_code error;fs::remove_all(fresh,error);throw;}
    return backup;
}

fs::path exportFrom(const fs::path& card,const fs::path& folder) {
    const auto data=toPsu(fromCard(card));
    fs::create_directories(folder);
    const auto file=freshName(folder,".psu");store(file,data);return file;
}

std::vector<fs::path> find(const std::vector<fs::path>& folders,std::size_t most) {
    std::vector<std::pair<fs::file_time_type,fs::path>> found;
    for(const auto& folder:folders) {
        std::error_code error;
        for(fs::directory_iterator it(folder,error),end;!error && it!=end;it.increment(error)) {
            auto kind=utf8(it->path().extension());
            std::transform(kind.begin(),kind.end(),kind.begin(),[](unsigned char c){return char(std::tolower(c));});
            std::error_code one;
            if((kind==".ps2" || kind==".cbs" || kind==".psu") && it->is_regular_file(one))found.emplace_back(it->last_write_time(one),it->path());
        }
    }
    std::sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.first>b.first;});
    if(found.size()>most)found.resize(most);
    std::vector<fs::path> files;for(auto& f:found)files.push_back(std::move(f.second));return files;
}
}
