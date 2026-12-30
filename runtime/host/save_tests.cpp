// Checks of what keeps the player's files, with made-up ones, without the game: the memory card's folder, import and
// export, the settings. Build bt2-save-tests, then
//     bt2-save-tests <an empty folder> [<a folder on a disk with less than 100 KB free>]
#include "host/save_files.h"
#include "host/settings.h"
#include "host/utf8.h"
#include "services/card_folder.h"
#include <chrono>
#include <cstdio>
#include <iterator>

namespace fs=std::filesystem;
namespace {
using Bytes=std::vector<std::uint8_t>;
const std::string game=save_files::game_folder,data_path="/"+game+"/"+game;
unsigned failed=0,checked=0;
void check(bool good,const std::string& what) {++checked;if(!good) {++failed;std::printf("FAILED: %s\n",what.c_str());}}
Bytes bytes(const fs::path& p) {std::ifstream in(p,std::ios::binary);return Bytes((std::istreambuf_iterator<char>(in)),{});}
void put(const fs::path& p,const Bytes& b) {fs::create_directories(p.parent_path());std::ofstream(p,std::ios::binary).write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));}
// A save the game would take: 16 KB of `value`, with its sum.
Bytes save(std::uint8_t value) {
    Bytes b(0x4000,value);std::uint32_t sum=0;
    for(std::size_t n=8;n<b.size();++n)sum+=n&1?b[n]<<8:b[n];
    sum&=0xFFFF;std::fill_n(b.begin(),8,std::uint8_t(0));b[0]=std::uint8_t(sum>>8);b[4]=std::uint8_t(sum);return b;
}
int write(CardFolder& card,const Bytes& b,bool wait=true) {
    const int fd=card.open(data_path,CardFolder::create_flag|CardFolder::write_flag);
    if(fd<0)return fd;
    if(const int n=card.write(fd,b);n!=int(b.size())) {card.close(fd);return n<0?n:-1;}
    const int result=card.close(fd);
    if(wait)whole_file::finish();
    return result;
}
bool leftOver(const fs::path& folder) {
    for(const auto& e:fs::recursive_directory_iterator(folder))if(e.path().extension()==whole_file::fresh)return true;
    return false;
}

void card(const fs::path& home) {
    const auto root=home/"Card 1",file=root/game/game,old=root/game/(game+whole_file::backup);
    fs::create_directories(root);
    CardFolder c(root);
    c.open("/"+game,CardFolder::folder_flag);
    check(write(c,save(1))==0 && bytes(file)==save(1),"a save is written");
    check(!fs::exists(old),"a new save has none before it");
    const auto free=c.freeClusters();
    check(write(c,save(2))==0 && bytes(file)==save(2) && bytes(old)==save(1),"the save before is kept");
    check(write(c,save(3))==0 && bytes(old)==save(2),"one of them");
    check(c.list("/"+game+"/*").size()==3 && c.freeClusters()==free && c.open(data_path+whole_file::backup,1)==CardFolder::no_entry,"the card does not show it");
    put(root/game/u8"\u30bb\u30fc\u30d6 \u0142.txt",{1});
    check(c.list("/"+game+"/*").size()==4,"a file with a foreign name is listed");
    fs::remove(root/game/u8"\u30bb\u30fc\u30d6 \u0142.txt");
#ifdef _WIN32
    fs::permissions(file,fs::perms(0222),fs::perm_options::remove);
    check(write(c,save(4))<0 && bytes(file)==save(3) && bytes(old)==save(2) && !leftOver(root),"a write-protected file stays and the game is told at once");
    fs::permissions(file,fs::perms(0222),fs::perm_options::add);
    // Held by another program: it can neither be replaced nor deleted.
    const HANDLE held=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    write(c,save(4));
    check(bytes(file)==save(3) && !leftOver(root),"a file that is held stays whole");
    CloseHandle(held);
    check(write(c,save(4))<0 && write(c,save(4))==0 && bytes(file)==save(4),"the game is told at the next save, and the one after is written");
#endif
    // How long the game waits for a save.
    double most[2]{},all[2]{};constexpr unsigned times=50;
    for(unsigned n=0;n<times;++n) {
        const auto one=save(std::uint8_t(n));
        const auto start=std::chrono::steady_clock::now();
        const auto passed=[&]{return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
        write(c,one,false);const double game_waits=passed();
        whole_file::finish();const double whole=passed();
        all[0]+=game_waits;most[0]=std::max(most[0],game_waits);all[1]+=whole;most[1]=std::max(most[1],whole);
    }
    std::printf("A save: the game waits %.1f ms, at most %.1f; on the disk after %.1f, at most %.1f\n",all[0]/times,most[0],all[1]/times,most[1]);
    write(c,save(7),false);
    check(c.open(data_path,CardFolder::read_flag)==0 && c.close(0)==0 && bytes(file)==save(7),"a save read at once is the new one");
    check(c.remove(data_path)==0 && c.remove("/"+game)==0 && !fs::exists(root/game),"a save is deleted with what is kept beside it");
}

void fullDisk(const fs::path& small_disk) {
    const auto file=small_disk/game/game;
    CardFolder c(small_disk);
    c.open("/"+game,CardFolder::folder_flag);
    check(write(c,save(1))==0,"the small disk holds one save");
    const auto settings=small_disk/"settings";
    put(settings,{'a'});
    for(std::size_t left=200*1024;left>=512;left/=2)put(small_disk/("fill "+std::to_string(left)),Bytes(left,1)); // What fits.
    check(write(c,save(2))<0,"the game is told that the disk is full");
    check(bytes(file)==save(1) && !leftOver(small_disk),"the save is as it was");
    check(!Settings{}.save(settings).empty() && bytes(settings)==Bytes{'a'},"so are the settings");
}

void import(const fs::path& home) {
    const auto saves=home/"saves",root=saves/"Card 1",folder=root/game,aside=root/(game+".bt2-old");
    const auto count=[&]{unsigned n=0;for(const auto& e:fs::directory_iterator(saves))n+=e.path().extension()==".psu";return n;};
    fs::create_directories(root);
    save_files::Save made;made.folder=game;made.files.push_back({game,0,{},{},save(5)}); // Without icons.
    save_files::importTo(root,made,saves);
    check(bytes(folder/game)==save(5) && save_files::fromCard(root).files.size()==1,"a save without icons is imported");
    put(folder/u8"\u30b3\u30d4\u30fc.txt",{7});
    made.files[0].data=save(6);
    const auto backup=save_files::importTo(root,made,saves);
    check(bytes(folder/game)==save(6) && save_files::read(backup).files[0].data==save(5),"the one before is a file that can be imported");
    check(bytes(folder/u8"\u30b3\u30d4\u30fc.txt")==Bytes{7},"a file no card could hold stays");
    check(!fs::exists(aside) && count()==1,"nothing is left over");
    check(save_files::recover(root,saves).empty(),"a whole card needs nothing");

    fs::rename(folder,aside);put(root/(game+whole_file::fresh)/game,save(9)); // Ended between the two renames.
    check(CardFolder(root).list("/*").empty(),"what is moved aside is not on the card");
    check(!save_files::recover(root,saves).empty() && bytes(folder/game)==save(6) && !fs::exists(aside) && !leftOver(root),"a save moved aside comes back");

    put(aside/game,save(8)); // A game begun since.
    const auto before=count();
    save_files::recover(root,saves);
    bool kept=false;
    for(const auto& p:save_files::find({saves},12))kept=kept || save_files::read(p).files[0].data==save(8);
    check(bytes(folder/game)==save(6) && !fs::exists(aside) && count()==before+1 && kept,"the older of two becomes a file");

    put(saves/u8"\u30bb\u30fc\u30d6 \u0142.psu",save_files::toPsu(made));put(saves/u8"x.\u0142\u30d6",{1});
    check(save_files::find({saves},12).size()==count(),"files with foreign names are found");
}

void settings(const fs::path& home) {
    const auto file=home/u8"\u0142\u30d6 settings";
    Settings s;s.music_volume=40;s.memory_card="Card 2";
    check(s.save(file).empty() && Settings::load(file)==s,"settings are written and read");
    const std::string damaged="music_volume = 40\nsuper_sampling = 3\nnonsense\nfuture = 1\nvoice_volume = 900\n\xff\xfe = \nmemory_card = Card 2\n";
    put(file,Bytes(damaged.begin(),damaged.end()));
    check(Settings::load(file)==s,"damaged lines are left out, the others count");
    put(file,Bytes(500,0));
    check(Settings::load(file)==Settings{} && Settings::load(home/"none")==Settings{},"without a file: the usual settings");
    // Files up to 2026-12-27: the original renderer's 16x at 60, the new one at the window's size, a rate of its own at 4x.
    const auto old=[](const std::string& text) {const auto s=Settings::parse(text);return std::tuple(s.super_sampling,s.window_resolution,s.frame_rate);};
    check(old("super_sampling = 16\nsixty_fps = 1\nnew_renderer = 0\nnew_renderer_rate = 90\n")==std::tuple(16u,false,60u)
        && old("super_sampling = 1\nsixty_fps = 0\n")==std::tuple(1u,false,30u)
        && old("super_sampling = 8\nsixty_fps = 1\nnew_renderer = 1\nnew_renderer_rate = 0\n")==std::tuple(8u,true,0u)
        && old("super_sampling = 4\nsixty_fps = 1\nnew_renderer = 0\nnew_renderer_rate = 120\nhigh_rate = 1\n")==std::tuple(4u,false,120u),"older files keep their resolution and frame rate");
    const auto blur=[](const std::string& text) {return Settings::parse(text).background_blur;};
    check(blur("light_blur = 1\n")==Settings::LightBlur && blur("light_blur = 0\n")==Settings::FullBlur && blur("light_blur = 1\nbackground_blur = 0\n")==Settings::NoBlur,"the old light blur is kept, the new key counts");
    check(Settings{}.newRendererLines()==448 && old("sixty_fps = 1\nframe_rate = 90\n")==std::tuple(1u,false,90u),"the new keys count before the old ones");
#ifdef _WIN32
    s.save(file);
    fs::permissions(file,fs::perms::owner_read);
    auto changed=s;changed.music_volume=0;
    const auto why=changed.save(file);
    check(!why.empty() && Settings::load(file)==s && !leftOver(home),"a file that is read-only stays, and the player is told: "+why);
    fs::permissions(file,fs::perms::all);
#endif
}
}

int main(int argc,char** argv) {
    if(argc<2)return 1;
    try {
        const fs::path home=argv[1];
        card(home);import(home/"import");settings(home);
        if(argc>2)fullDisk(argv[2]);
    } catch(const std::exception& e) {check(false,std::string("ended by: ")+e.what());}
    std::printf("%u checks, %u failed\n",checked,failed);
    return failed!=0;
}
