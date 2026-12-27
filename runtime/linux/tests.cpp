// Checks of the Linux parts without the game: stacks, exceptions across them, main RAM's addresses, keys, gamepads' order of
// presses, drawing, text and the router's port (against a router made here). SDL's dummy drivers need no desktop.
#include "ee/ps2_fpu.h"
#include "ee/retained_ee_stack.h"
#include "host/painter.h"
#include "host/picture_layout.h"
#include "host/sockets.h"
#include "host/upnp_port.h"
#include "host/viewer_window.h"
#include "linux/audio_device.h"
#include "linux/host_input.h"
#include "linux/thread_stack.h"
#include "native/low_memory.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <memory>
#include <numeric>
#include <stdexcept>
#include <thread>

namespace {
unsigned failed=0,checked=0;
void check(bool good,const char* what) {++checked;if(!good) {++failed;std::printf("FAILED: %s\n",what);}}

void stacks() {
    std::string order;
    RetainedEeStack* self=nullptr;
    RetainedEeStack a([&] {
        order+='a';
        try {throw std::runtime_error("held");} catch(const std::exception& e) {self->yield();order+=e.what();} // Waits inside a catch block.
        volatile double x=2;order+=std::sqrt(x)>1.41?'y':'n';
    });
    self=&a;
    a.resume();
    check(a.state()==RetainedEeStack::State::Waiting,"a stack waits");
    try {throw std::logic_error("other");} catch(const std::exception& e) {order+=e.what();a.resume();check(std::string(std::current_exception()?e.what():"")=="other","the parent's exception is its own");}
    check(order=="aotherheldy","the stacks' order");check(a.state()==RetainedEeStack::State::Completed,"a stack completes");

    RetainedEeStack throws([]{throw std::runtime_error("through");});
    std::string caught;try {throws.resume();} catch(const std::exception& e) {caught=e.what();}
    check(caught=="through","an exception leaves a stack");

    bool unwound=false;
    {
        RetainedEeStack* inner=nullptr;
        RetainedEeStack cancelled([&]{struct Guard {bool& on;~Guard() {on=true;}} guard{unwound};inner->yield();});
        inner=&cancelled;cancelled.resume();
    }
    check(unwound,"a cancelled stack unwinds");

    RetainedEeStack* turns=nullptr;unsigned count=0;
    RetainedEeStack many([&]{for(;;) {++count;if(count==100000)return;turns->yield();}});
    turns=&many;while(many.state()!=RetainedEeStack::State::Completed)many.resume();
    check(count==100000,"100,000 switches");
}

void memory() {
    constexpr std::size_t ram=32u<<20;
    auto* const main=static_cast<std::uint8_t*>(low_memory::allocateMainRam(ram));
    check(main && low_memory::mapped(),"main RAM lies at the PS2's addresses");
    if(!main)return;
    main[0x123456]=0x5A;
    const auto at=[](std::uintptr_t address) {return *reinterpret_cast<volatile std::uint8_t*>(address);};
    check(at(0x00123456)==0x5A && at(0x20123456)==0x5A && at(0x30123456)==0x5A,"the three views are one memory");
    check(low_memory::release(main),"main RAM is given back");
}

// Each operation against the same one in double precision, cut by hand: a compiler that moves it across the change of the
// rounding mode shows here.
float cut(double exact) {
    float f=float(exact);
    if(std::abs(double(f))>std::abs(exact))f=std::nextafterf(f,0.0f);
    return f;
}
void floats() {
    std::uint32_t seed=12345;const auto next=[&]{seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
    const auto some=[&]{return std::bit_cast<float>((next()&0x807FFFFFu)|((112+next()%32)<<23));};
    unsigned mul=0,add=0,div=0,root=0,near_div=0,from_int=0;
    for(unsigned n=0;n<2000000;++n) {
        const float a=some(),b=some();const std::int32_t i=std::int32_t(next());
        mul+=ps2_fpu_mul(a,b)!=cut(double(a)*b);
        add+=ps2_vu_add(a,b)!=cut(double(a)+b); // Exact in double: the exponents are at most 31 apart.
        div+=ps2_vu_div(a,b)!=cut(double(a)/b); // A quotient of floats is never so near a float that double rounds onto it.
        root+=ps2_vu_sqrt(a)!=cut(std::sqrt(std::abs(double(a))));
        near_div+=ps2_fpu_div(a,b)!=float(double(a)/b);
        from_int+=ps2_fpu_cvt_s_w(i)!=cut(i);
    }
    check(!mul,"MUL rounds toward zero");check(!add,"ADD rounds toward zero");check(!div,"VU0's DIV rounds toward zero");
    check(!root,"VU0's SQRT rounds toward zero");check(!near_div,"DIV.S rounds to nearest");check(!from_int,"CVT.S.W rounds toward zero");
}

void drawing() {
    Painter p(40,40);
    const Painter::Point square[]={{10,10},{30,10},{30,30},{10,30}};
    p.polygon(square,4,Painter::colour(255,0,0));
    check(p.pixels()[20*40+20]==0xFF0000 && p.pixels()[5*40+5]==0 && p.pixels()[10*40+10]==0xFF0000 && p.pixels()[10*40+9]==0,"a polygon fills its pixels");
    Painter c(40,40);c.disc(0,0,40,40,Painter::colour(255,255,255));
    double area=0;for(unsigned n=0;n<1600;++n)area+=(c.pixels()[n]&255)/255.0;
    check(std::abs(area-3.14159265*400)<8,"a disc's area");
    check(charactersOf("a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80")==U"a\u00E9\u20AC\U0001F600" && charactersOf("\xC0\x80x\xE2\x82")==U"\uFFFD\uFFFDx\uFFFD\uFFFD","UTF-8");
    const auto whole=picture_layout::placement(1920,1080,640,448,false,true),wide=picture_layout::placement(1920,1080,640,448,true,false);
    check(whole.width==1280 && whole.height==896 && whole.x==320 && whole.y==92,"a picture in whole multiples");
    check(wide.width==1918 && wide.height==1080,"a widescreen picture");
    if(!TrueType::system()) {std::puts("No font here: text not checked");return;}
    const auto font=Painter::font(32);
    Painter t(400,60);const int width=t.extent("Hamburg 0123",font);
    t.text("Hamburg 0123",0,0,font,Painter::colour(255,255,255));
    int right=0;double ink=0;
    for(int y=0;y<60;++y)for(int x=0;x<400;++x)if(const auto v=t.pixels()[y*400+x]&255) {right=std::max(right,x);ink+=v/255.0;}
    check(width>120 && width<260 && std::abs(right-width)<8 && ink>600 && ink<2600,"a line of text");
    Painter::release(font);
    if(const char* out=std::getenv("BT2_TEST_PICTURE"))if(std::FILE* f=std::fopen(out,"wb")) { // To look at.
        std::fprintf(f,"P6 400 60 255\n");for(int n=0;n<24000;++n)for(int s:{16,8,0})std::fputc(int(t.pixels()[n]>>s&255),f);
        std::fclose(f);
    }
}

void key(SDL_Scancode code,bool down) {
    SDL_Event e{};e.type=down?SDL_EVENT_KEY_DOWN:SDL_EVENT_KEY_UP;e.key.scancode=code;e.key.down=down;SDL_PushEvent(&e);
}
void window() {
    ViewerWindow view;DisplayFrame frame;frame.width=640;frame.height=448;frame.bgra.assign(640*448,0xFF112233u);
    view.setStatus("60");view.present(frame,1);
    check(view.opened() && !view.closed() && view.clientSize()==std::pair(1280u,896u),"a window of twice the picture");
    view.setLayout(1,false);view.pump();check(view.clientSize()==std::pair(640u,448u),"a window's size changes");
    HostInput input;(void)input.takePressed();
    key(SDL_SCANCODE_Z,true);key(SDL_SCANCODE_Z,false);key(SDL_SCANCODE_RSHIFT,true);view.pump();
    const auto pressed=input.takePressed();
    check(pressed.keys['Z'] && !HostInput::keyDown('Z'),"a tap between two looks counts");
    check(HostInput::keyDown(VK_SHIFT) && HostInput::keyDown(0xA1) && !HostInput::keyDown(0xA0),"Shift is either Shift");
    check(!input.takePressed().keys['Z'],"a press counts once");
    check(desktop::keyName(VK_ESCAPE)=="Escape" && desktop::keyName('Z')=="Z" && desktop::keyName(7).empty(),"the keys' names");

    SDL_VirtualJoystickDesc description;SDL_INIT_INTERFACE(&description);
    description.type=SDL_JOYSTICK_TYPE_GAMEPAD;description.naxes=6;description.nbuttons=15;description.name="Test pad";
    (void)input.gamepads();
    const auto id=SDL_AttachVirtualJoystick(&description);
    view.pump();
    check(id && input.gamepads().size()==1,"a gamepad is found");
    if(auto* const stick=SDL_OpenJoystick(id)) {
        (void)input.takePressed();
        SDL_SetJoystickVirtualButton(stick,SDL_GAMEPAD_BUTTON_SOUTH,true);SDL_SetJoystickVirtualAxis(stick,SDL_GAMEPAD_AXIS_LEFTY,-32768);
        SDL_SetJoystickVirtualAxis(stick,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,32767);
        view.pump();
        const auto state=input.gamepad();const auto pads=input.takePressed().pads;
        check(state.held(GamepadState::South) && state.held(GamepadState::LeftTrigger) && !state.held(GamepadState::RightTrigger) && state.ly==0 && state.lx==0x80,"a gamepad's state");
        const auto listed=input.gamepads();
        check(pads.size()==1 && pads[0].buttons==(1u<<GamepadState::South|1u<<GamepadState::LeftTrigger),"a gamepad's presses");
        check(listed.size()==1 && pads.size()==1 && listed[0].id && listed[0].id==pads[0].id,"its presses carry its number");
        SDL_CloseJoystick(stick);SDL_DetachVirtualJoystick(id);
        view.pump();check(input.gamepads().empty(),"a gamepad goes");
    }
    check(desktop::copyText("SC07-3ZKY") && desktop::clipboardText()=="SC07-3ZKY","the clipboard");
    SDL_Event close{};close.type=SDL_EVENT_QUIT;SDL_PushEvent(&close);view.pump();check(view.closed(),"the window closes");
}

void sound() {
    AudioDevice device(48000,2,4800);
    device.fillTo(2400);check(device.queuedFrames()>1000,"sound is queued");
    const std::vector<std::int16_t> field(801*2);
    const auto begin=std::chrono::steady_clock::now();
    for(unsigned n=0;n<30;++n)device.write(field);
    const double took=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
    check(device.waits>0 && took>0.25 && took<0.7,"a full device holds the writer");
}

void threadStack() {
    std::atomic<bool> stop{false};pthread_t id{};std::atomic<bool> ready{false};
    std::thread worker([&]{id=pthread_self();ready=true;while(!stop)sleepMs(1);});
    while(!ready)sleepMs(1);
    check(thread_stack::of(id).find("bt2-linux-tests+0x")!=std::string::npos,"another thread's call stack");
    stop=true;worker.join();
}

// A router as UpnpPort meets it, on this machine.
void router() {
    const std::string local=UpnpPort::localAddress();
    if(local.empty()) {std::puts("No network here: UPnP not checked");return;}
    in_addr address{};inet_pton(AF_INET,local.c_str(),&address);
    const int web=::socket(AF_INET,SOCK_STREAM,0),search=::socket(AF_INET,SOCK_DGRAM,0);
    sockaddr_in at{};at.sin_family=AF_INET;at.sin_addr=address;socklen_t size=sizeof at;
    check(!bind(web,reinterpret_cast<sockaddr*>(&at),sizeof at) && !listen(web,8) && !getsockname(web,reinterpret_cast<sockaddr*>(&at),&size),"the test router's port");
    sockaddr_in group{};group.sin_family=AF_INET;group.sin_port=htons(1900);
    const int again=1;setsockopt(search,SOL_SOCKET,SO_REUSEADDR,&again,sizeof again);
    ip_mreq member{};inet_pton(AF_INET,"239.255.255.250",&member.imr_multiaddr);member.imr_interface=address;
    check(!bind(search,reinterpret_cast<sockaddr*>(&group),sizeof group) && !setsockopt(search,IPPROTO_IP,IP_ADD_MEMBERSHIP,&member,sizeof member),"the test router listens");
    std::atomic<bool> stop{false};std::string log;
    std::thread serves([&] {
        while(!stop) {
            pollfd both[2]={{web,POLLIN,0},{search,POLLIN,0}};
            if(poll(both,2,50)<=0)continue;
            char text[8192];
            if(both[1].revents&POLLIN) {
                sockaddr_in from{};socklen_t n=sizeof from;
                if(recvfrom(search,text,sizeof text,0,reinterpret_cast<sockaddr*>(&from),&n)>0) {
                    const std::string answer="HTTP/1.1 200 OK\r\nST: x\r\nLocation: http://"+local+":"+std::to_string(ntohs(at.sin_port))+"/d.xml\r\n\r\n";
                    sendto(search,answer.data(),answer.size(),0,reinterpret_cast<sockaddr*>(&from),sizeof from);
                }
            }
            if(both[0].revents&POLLIN) {
                const int s=accept(web,nullptr,nullptr);
                std::string request;const timeval patience{0,300000};setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&patience,sizeof patience);
                while(request.find("</s:Envelope>")==std::string::npos && !(request.starts_with("GET") && request.ends_with("\r\n\r\n"))) {
                    const auto n=recv(s,text,sizeof text,0);if(n<=0)break;request.append(text,std::size_t(n));
                }
                std::string body;
                if(request.starts_with("GET /d.xml"))body="<root><device><serviceList><service><serviceType>urn:schemas-upnp-org:service:Other:1</serviceType><controlURL>/wrong</controlURL></service>"
                    "<service><serviceType>urn:schemas-upnp-org:service:WANIPConnection:1</serviceType><controlURL>/ctl</controlURL></service></serviceList></device></root>";
                else if(request.starts_with("POST /ctl")) {
                    for(const char* const action:{"AddPortMapping","GetExternalIPAddress","DeletePortMapping"})
                        if(request.find("#"+std::string(action)+"\"")!=std::string::npos)log+=action[0];
                    if(request.find("<NewExternalPort>27015</NewExternalPort>")!=std::string::npos && request.find(local)!=std::string::npos)log+='+';
                    if(request.find("#GetExternal")!=std::string::npos)body="<u:R><NewExternalIPAddress>203.0.113.7</NewExternalIPAddress></u:R>";
                }
                const std::string answer="HTTP/1.1 200 OK\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
                send(s,answer.data(),answer.size(),MSG_NOSIGNAL);close(s);
            }
        }
    });
    {
        UpnpPort port(27015);
        for(unsigned n=0;n<600 && port.state()==UpnpPort::State::Asking;++n)sleepMs(10);
        check(port.state()==UpnpPort::State::Opened && port.externalAddress()=="203.0.113.7",("the router opens the port "+port.failure()).c_str());
    }
    stop=true;serves.join();close(web);close(search);
    check(log=="A+GD+","the router is asked in order, and told at the end");
}
}

int main() {
    static std::unique_ptr<AudioDevice> left_open; // Older than SDL's start and closed after main, as the program's: a crash there is the exit code.
    setenv("SDL_VIDEO_DRIVER","dummy",0);setenv("SDL_AUDIO_DRIVER","dummy",0);
    for(const auto& [name,part]:{std::pair{"stacks",stacks},{"memory",memory},{"floats",floats},{"drawing",drawing},{"window",window},{"sound",sound},{"thread stack",threadStack},{"router",router}})
        try {part();} catch(const std::exception& e) {check(false,(std::string(name)+": "+e.what()).c_str());}
    try {left_open=std::make_unique<AudioDevice>(48000,2,4800);} catch(const std::exception& e) {check(false,e.what());}
    std::printf("%u checks, %u failed\n",checked,failed);
    return failed?1:0;
}
