// Reads a TrueType font and draws its characters with smooth edges: what the menus need of a font, without a library
// that every Linux would have to bring along. Outlines are drawn as they are, without hinting.
#pragma once
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class TrueType {
public:
    static std::optional<TrueType> open(const std::filesystem::path& path); // Empty: not a font this can draw.
    static const TrueType* system(); // The desktop's font for the menus (BT2_FONT names another); null without any.

    // How much of each pixel a character covers, 0 to 255. (left, top) is from the pen on the base line, y down.
    struct Glyph {int left=0,top=0;unsigned width=0,height=0;std::vector<std::uint8_t> cover;double advance=0;};
    Glyph draw(char32_t character,double size) const; // `size`: pixels per em.
    double ascent(double size) const {return ascent_*size/em_;}
    double height(double size) const {return (ascent_+descent_)*size/em_;}
private:
    struct Point {double x=0,y=0;bool on=true;};
    using Outline=std::vector<std::vector<Point>>;
    struct Table {std::size_t at=0,size=0;};
    bool read();
    unsigned u8(std::size_t at) const {return at<bytes_.size()?bytes_[at]:0;}
    unsigned u16(std::size_t at) const {return u8(at)<<8|u8(at+1);}
    int i16(std::size_t at) const {return std::int16_t(u16(at));}
    std::uint32_t u32(std::size_t at) const {return std::uint32_t(u16(at))<<16|u16(at+2);}
    unsigned glyphOf(char32_t character) const;
    void outline(unsigned glyph,Outline& out,unsigned depth) const;
    std::vector<std::uint8_t> bytes_;
    Table glyf_,loca_,hmtx_;std::size_t cmap_=0;unsigned cmap_format_=0;
    unsigned glyphs_=0,metrics_=0;bool long_loca_=false;
    double em_=1000,ascent_=0,descent_=0;
};
