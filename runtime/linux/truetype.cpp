#include "linux/truetype.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>

std::optional<TrueType> TrueType::open(const std::filesystem::path& path) {
    std::ifstream in(path,std::ios::binary);
    if(!in)return std::nullopt;
    TrueType font;
    font.bytes_.assign(std::istreambuf_iterator<char>(in),{});
    if(!font.read())return std::nullopt;
    return font;
}

bool TrueType::read() {
    std::size_t start=0;
    if(u32(0)==0x74746366u)start=u32(12); // A collection: its first font.
    if(u32(start)!=0x00010000u && u32(start)!=0x74727565u)return false; // Outlines of another kind (OpenType's CFF).
    Table head,hhea,maxp,cmap;
    for(unsigned n=0;n<u16(start+4);++n) {
        const std::size_t at=start+12+16*n;
        const Table table{u32(at+8),u32(at+12)};
        if(table.at>bytes_.size() || table.size>bytes_.size()-table.at)return false;
        switch(u32(at)) {
        case 0x68656164u:head=table;break;  // head
        case 0x68686561u:hhea=table;break;  // hhea
        case 0x6D617870u:maxp=table;break;  // maxp
        case 0x636D6170u:cmap=table;break;  // cmap
        case 0x676C7966u:glyf_=table;break; // glyf
        case 0x6C6F6361u:loca_=table;break; // loca
        case 0x686D7478u:hmtx_=table;break; // hmtx
        default:break;
        }
    }
    if(!head.size || !hhea.size || !maxp.size || !cmap.size || !glyf_.size || !loca_.size || !hmtx_.size)return false;
    em_=u16(head.at+18);long_loca_=i16(head.at+50)!=0;
    ascent_=i16(hhea.at+4);descent_=-i16(hhea.at+6);metrics_=u16(hhea.at+34);glyphs_=u16(maxp.at+4);
    if(em_<16 || !metrics_ || !glyphs_)return false;
    // The characters: Unicode's whole range (format 12) before its first 65,536 (format 4).
    for(unsigned n=0;n<u16(cmap.at+2);++n) {
        const unsigned system=u16(cmap.at+4+8*n),kind=u16(cmap.at+6+8*n);
        if(system!=0 && !(system==3 && (kind==1 || kind==10)))continue;
        const std::size_t at=cmap.at+u32(cmap.at+8+8*n);
        const unsigned format=u16(at);
        if((format==4 || format==12) && format>cmap_format_) {cmap_=at;cmap_format_=format;}
    }
    return cmap_format_!=0;
}

unsigned TrueType::glyphOf(char32_t character) const {
    if(cmap_format_==12) {
        std::uint32_t low=0,high=std::min<std::uint32_t>(u32(cmap_+12),std::uint32_t(bytes_.size()/12));
        while(low<high) {
            const auto middle=low+(high-low)/2;const std::size_t group=cmap_+16+12*std::size_t(middle);
            if(character>u32(group+4))low=middle+1;
            else if(character<u32(group))high=middle;
            else return u32(group+8)+(character-u32(group));
        }
        return 0;
    }
    if(character>0xFFFF)return 0;
    const unsigned doubled=u16(cmap_+6);
    for(unsigned n=0;n<doubled;n+=2) {
        const std::size_t end=cmap_+14+n;
        if(character>u16(end))continue;
        const std::size_t start=end+doubled+2,delta=start+doubled,range=delta+doubled;
        if(character<u16(start))return 0;
        if(!u16(range))return (character+u16(delta))&0xFFFF;
        const unsigned glyph=u16(range+u16(range)+2*(character-u16(start)));
        return glyph?(glyph+u16(delta))&0xFFFF:0;
    }
    return 0;
}

void TrueType::outline(unsigned glyph,Outline& out,unsigned depth) const {
    if(glyph>=glyphs_ || depth>5)return;
    const std::size_t entry=loca_.at+std::size_t(glyph)*(long_loca_?4:2);
    const std::size_t from=long_loca_?u32(entry):2*std::size_t(u16(entry)),to=long_loca_?u32(entry+4):2*std::size_t(u16(entry+2));
    if(from>=to || to>glyf_.size)return; // Empty, as a space is.
    std::size_t at=glyf_.at+from;const std::size_t limit=glyf_.at+to;
    const int contours=i16(at);at+=10;
    if(contours<0) { // Made of other characters: an accent over a letter.
        for(unsigned flags=0x20;flags&0x20 && at<limit;) {
            flags=u16(at);const unsigned part=u16(at+2);at+=4;
            double a=1,b=0,c=0,d=1,x=0,y=0;
            if(flags&1) {if(flags&2) {x=i16(at);y=i16(at+2);}at+=4;}
            else {if(flags&2) {x=std::int8_t(u8(at));y=std::int8_t(u8(at+1));}at+=2;}
            const auto number=[&]{const double v=i16(at)/16384.0;at+=2;return v;};
            if(flags&0x08)a=d=number();
            else if(flags&0x40) {a=number();d=number();}
            else if(flags&0x80) {a=number();b=number();c=number();d=number();}
            Outline piece;outline(part,piece,depth+1);
            for(auto& contour:piece) {
                for(auto& p:contour)p={a*p.x+c*p.y+x,b*p.x+d*p.y+y,p.on};
                out.push_back(std::move(contour));
            }
        }
        return;
    }
    if(!contours)return;
    const std::size_t ends=at;
    const unsigned count=u16(ends+2*std::size_t(contours-1))+1;
    at+=2*std::size_t(contours);at+=2+u16(at); // The hinting program is passed over.
    std::vector<std::uint8_t> flags;
    while(flags.size()<count && at<limit) {
        const auto flag=std::uint8_t(u8(at++));
        for(unsigned n=flag&8?u8(at++)+1:1;n && flags.size()<count;--n)flags.push_back(flag);
    }
    if(flags.size()<count)return;
    std::vector<Point> points(count);
    const auto coordinates=[&](unsigned is_short,unsigned same,double Point::*member) {
        int value=0;
        for(unsigned n=0;n<count;++n) {
            if(flags[n]&is_short) {const int step=int(u8(at++));value+=flags[n]&same?step:-step;}
            else if(!(flags[n]&same)) {value+=i16(at);at+=2;}
            points[n].*member=value;
        }
    };
    coordinates(2,16,&Point::x);coordinates(4,32,&Point::y);
    for(unsigned n=0;n<count;++n)points[n].on=flags[n]&1;
    unsigned first=0;
    for(int c=0;c<contours;++c) {
        const unsigned last=u16(ends+2*std::size_t(c));
        if(last<first || last>=count)return;
        out.emplace_back(points.begin()+first,points.begin()+last+1);
        first=last+1;
    }
}

TrueType::Glyph TrueType::draw(char32_t character,double size) const {
    Glyph glyph;
    const unsigned number=glyphOf(character);
    const double scale=size/em_;
    glyph.advance=u16(hmtx_.at+4*std::size_t(std::min(number,metrics_-1)))*scale;
    Outline contours;outline(number,contours,0);
    // The curves as short lines, in pixels, y down.
    struct Line {double x0,y0,x1,y1;};
    std::vector<Line> lines;
    for(const auto& contour:contours) {
        const std::size_t n=contour.size();
        if(n<2)continue;
        const auto at=[&](std::size_t i){auto p=contour[i%n];p.x*=scale;p.y*=-scale;return p;};
        const auto middle=[](const Point& a,const Point& b){return Point{(a.x+b.x)/2,(a.y+b.y)/2,true};};
        std::size_t begin=0;
        while(begin<n && !contour[begin].on)++begin;
        const Point first=begin<n?at(begin):middle(at(0),at(n-1)); // Without a point on the line one lies between two others.
        if(begin==n)begin=n-1;
        Point pen=first;
        const auto line=[&](const Point& to){lines.push_back({pen.x,pen.y,to.x,to.y});pen=to;};
        for(std::size_t i=1;i<=n;++i) {
            const Point p=at(begin+i);
            if(p.on) {line(p);continue;}
            const Point next=at(begin+i+1),end=i==n?first:next.on?next:middle(p,next),start=pen;
            const int steps=std::clamp(int(std::sqrt(std::hypot(start.x-2*p.x+end.x,start.y-2*p.y+end.y))*2)+1,1,16);
            for(int s=1;s<=steps;++s) {
                const double t=double(s)/steps,u=1-t;
                line({u*u*start.x+2*u*t*p.x+t*t*end.x,u*u*start.y+2*u*t*p.y+t*t*end.y,true});
            }
            if(next.on)++i;
        }
        if(pen.x!=first.x || pen.y!=first.y)line(first);
    }
    if(lines.empty())return glyph;
    double left=1e9,right=-1e9,top=1e9,bottom=-1e9;
    for(const auto& l:lines) {
        left=std::min({left,l.x0,l.x1});right=std::max({right,l.x0,l.x1});
        top=std::min({top,l.y0,l.y1});bottom=std::max({bottom,l.y0,l.y1});
    }
    glyph.left=int(std::floor(left));glyph.top=int(std::floor(top));
    glyph.width=unsigned(int(std::ceil(right))-glyph.left+1);glyph.height=unsigned(int(std::ceil(bottom))-glyph.top+1);
    if(glyph.width>4096 || glyph.height>4096)return Glyph{0,0,0,0,{},glyph.advance};
    glyph.cover.assign(std::size_t(glyph.width)*glyph.height,0);
    // Each row is cut into lines; between two crossings the inside is covered, its ends by their exact share.
    constexpr int cuts=8;
    std::vector<double> row(glyph.width);
    struct Crossing {double x;int turn;};
    std::vector<Crossing> crossings;
    for(unsigned y=0;y<glyph.height;++y) {
        std::fill(row.begin(),row.end(),0.0);
        for(int cut=0;cut<cuts;++cut) {
            const double at=glyph.top+double(y)+(cut+0.5)/cuts;
            crossings.clear();
            for(const auto& l:lines)if((l.y0<=at)!=(l.y1<=at))
                crossings.push_back({l.x0+(at-l.y0)/(l.y1-l.y0)*(l.x1-l.x0)-glyph.left,l.y1>l.y0?1:-1});
            std::sort(crossings.begin(),crossings.end(),[](const Crossing& a,const Crossing& b){return a.x<b.x;});
            int inside=0;
            for(std::size_t n=0;n+1<crossings.size();++n) {
                inside+=crossings[n].turn;
                if(!inside)continue;
                const double from=crossings[n].x,to=crossings[n+1].x;
                for(int x=std::max(int(from),0);x<int(glyph.width) && x<to;++x)row[std::size_t(x)]+=std::max(0.0,std::min(to,x+1.0)-std::max(from,double(x)));
            }
        }
        for(unsigned x=0;x<glyph.width;++x)glyph.cover[std::size_t(y)*glyph.width+x]=std::uint8_t(std::min(row[x]/cuts,1.0)*255+0.5);
    }
    return glyph;
}

const TrueType* TrueType::system() {
    static const std::optional<TrueType> font=[]() -> std::optional<TrueType> {
        if(const char* const named=std::getenv("BT2_FONT"))return open(named);
        // The desktops' plain fonts, the most like Windows' menu font first.
        static constexpr const char* wanted[]={"NotoSans-Regular.ttf","NotoSans[wght].ttf","NotoSans[wdth,wght].ttf","OpenSans-Regular.ttf","Ubuntu-R.ttf",
            "Ubuntu[wdth,wght].ttf","Roboto-Regular.ttf","LiberationSans-Regular.ttf","DejaVuSans.ttf","Arimo-Regular.ttf","FreeSans.ttf"};
        std::vector<std::filesystem::path> folders;
        if(const char* const home=std::getenv("HOME")) {folders.push_back(std::filesystem::path(home)/".local/share/fonts");folders.push_back(std::filesystem::path(home)/".fonts");}
        for(const char* const folder:{"/usr/share/fonts","/usr/local/share/fonts","/run/current-system/sw/share/X11/fonts","/run/host/fonts"})folders.emplace_back(folder);
        std::unordered_map<std::string,std::filesystem::path> found;std::vector<std::filesystem::path> others;
        for(const auto& folder:folders) {
            std::error_code error;
            for(std::filesystem::recursive_directory_iterator at(folder,std::filesystem::directory_options::follow_directory_symlink
                    |std::filesystem::directory_options::skip_permission_denied,error),end;!error && at!=end;at.increment(error)) {
                if(at->path().extension()!=".ttf")continue;
                const auto name=at->path().filename().string();
                found.emplace(name,at->path());
                if(name.ends_with("Sans-Regular.ttf") || name.ends_with("-Regular.ttf"))others.push_back(at->path());
            }
        }
        for(const char* const name:wanted)if(const auto at=found.find(name);at!=found.end())if(auto good=open(at->second))return good;
        std::sort(others.begin(),others.end());
        for(const auto& path:others)if(auto good=open(path);good && good->glyphOf(U'a') && good->glyphOf(U'0'))return good;
        return std::nullopt;
    }();
    return font?&*font:nullptr;
}
