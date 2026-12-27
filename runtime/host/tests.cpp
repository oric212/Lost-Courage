// Checks of runtime/host without the game, a window or a controller: the online session against made-up packets, on
// 127.0.0.x only. ninja bt2-host-tests, then run it.
#include "host/net_lockstep.h"
#include "host/sockets.h"
#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>

namespace {
using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
unsigned failed=0,checked=0;
void check(bool good,const char* what) {++checked;if(!good)++failed;std::printf("%s: %s\n",good?"ok":"FAILED",what);std::fflush(stdout);}

// A third machine: a plain socket on an address of its own (all of 127/8 is this PC).
struct Stranger {
    SOCKET s;sockaddr_in to{};
    Stranger(const char* own,std::uint16_t port):s(::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP)) {
        sockaddr_in at{};at.sin_family=AF_INET;inet_pton(AF_INET,own,&at.sin_addr);
        if(::bind(s,reinterpret_cast<sockaddr*>(&at),sizeof at))std::puts("FAILED: no socket"),++failed;
        sockets::ignoreRefusals(s);
        to.sin_family=AF_INET;to.sin_port=htons(port);inet_pton(AF_INET,"127.0.0.1",&to.sin_addr);
    }
    ~Stranger() {closesocket(s);}
    void send(const std::vector<std::uint8_t>& p) {::sendto(s,reinterpret_cast<const char*>(p.data()),int(p.size()),0,reinterpret_cast<sockaddr*>(&to),sizeof to);}
    std::vector<std::uint8_t> receive(int ms) {
        WSAPOLLFD p{s,POLLRDNORM,0};std::vector<std::uint8_t> out(1500);
        if(sockets::poll(&p,1,ms)<=0)return {};
        const int n=int(::recv(s,reinterpret_cast<char*>(out.data()),int(out.size()),0));out.resize(std::size_t(n<0?0:n));return out;
    }
};
struct Bytes {
    std::vector<std::uint8_t> b;
    explicit Bytes(unsigned kind):b{'B','T','2','L',std::uint8_t(kind)} {}
    Bytes& put(std::uint64_t v,unsigned size) {for(unsigned n=0;n<size;++n)b.push_back(std::uint8_t(v>>(8*n)));return *this;}
};
std::vector<std::uint8_t> hello(std::uint64_t program,std::uint64_t greeting,std::uint32_t rules=0) {return Bytes(1).put(program,8).put(rules,4).put(0,4).put(greeting,8).b;}
std::vector<std::uint8_t> inputs(std::uint64_t session,std::uint32_t has,std::uint32_t first,unsigned count,std::uint32_t check_field,std::uint32_t stamp) {
    Bytes p(3);p.put(session,8).put(has,4).put(first,4).put(count,1);
    for(unsigned n=0;n<count;++n)p.put(0xFFFF,2).put(0,4);
    return p.put(check_field,4).put(0x1234,8).put(stamp,4).put(0,4).put(0xFFFF,2).b;
}
PadInput press(unsigned side,unsigned n) {PadInput p;p.pressed=std::uint16_t(n*2654435761u>>7^side*0x5A5A);return p;}

struct Side {
    std::unique_ptr<LockstepTransport> link;std::unique_ptr<Lockstep> session;
    std::string ended;bool connected=false;unsigned wrong=0,played=0;double seconds=0;
    Side(std::unique_ptr<LockstepTransport> l,LockstepOptions o):link(std::move(l)) {session=std::make_unique<Lockstep>(*link,o);}
    void connect(std::chrono::milliseconds limit) {try {connected=session->connect(limit);} catch(const std::exception& e) {ended=e.what();}}
    // `fields` fields; `pace`: at 60 a second.
    void play(unsigned fields,bool pace=true) {
        const auto begin=Clock::now();auto due=begin;
        try {
            for(unsigned n=0;n<fields;++n) {
                if(pace)std::this_thread::sleep_until(due+=16683us);
                const auto got=session->field(press(session->host()?1:2,played),0x77);
                const unsigned d=session->delay();
                for(unsigned side=0;side<2;++side)
                    wrong+=played>=d?!(got[side]==press(side+1,played-d)):!(got[side]==PadInput{});
                ++played;
            }
        } catch(const std::exception& e) {ended=e.what();}
        seconds=std::chrono::duration<double>(Clock::now()-begin).count();
    }
};
LockstepOptions options(bool host,std::uint64_t program=42) {LockstepOptions o;o.host=host;o.program=program;o.delay=host?2:0;o.silence=1500ms;o.first_silence=4000ms;return o;}
struct Two {
    std::unique_ptr<Side> host,joiner;
    explicit Two(std::uint16_t port,LockstepOptions h=options(true),LockstepOptions j=options(false)) {
        host=std::make_unique<Side>(hostUdp(port),h);joiner=std::make_unique<Side>(joinUdp("127.0.0.1",port),j);
    }
    void connect(std::chrono::milliseconds limit=5s) {std::thread t([&]{joiner->connect(limit);});host->connect(limit);t.join();}
    void play(unsigned fields) {std::thread t([&]{joiner->play(fields);});host->play(fields);t.join();}
    bool alike(unsigned fields) const {return host->ended.empty() && joiner->ended.empty() && host->played==fields && joiner->played==fields && !host->wrong && !joiner->wrong;}
};

void waiting() {
    {
        Two two(27411);
        two.host->link->punch({{"127.0.0.1",9,false}}); // The reply code names 127.0.0.1 (port 9 takes nothing).
        Stranger other("127.0.0.2",27411);
        for(int n=0;n<5;++n) {other.send(hello(7,1));other.send(hello(42,2,1));}
        two.host->connect(300ms);
        check(!two.host->connected && two.host->ended.empty(),"a wrong greeting from outside the reply code does not end the wait");
        const auto told=other.receive(500);
        check(told.size()==14 && told[4]==4 && told[5]==2,"but its sender learns that the builds differ");
        for(int n=0;n<5;++n)other.send(hello(42,3));
        other.send(Bytes(5).put(2,1).put(0,2).put(3,8).put(999,8).b); // A start with a made-up number.
        two.host->connect(300ms);
        check(!two.host->connected,"a greeting alone, or a start with a made-up number, starts nothing");
        two.connect();two.play(120);
        check(two.host->connected && two.joiner->connected && two.alike(120),"the awaited player still gets in after strangers' greetings");
    }
    {
        Two two(27412,options(true),options(false,43));two.connect(3s);
        check(two.host->session->refusal()==Lockstep::Refusal::Version && two.joiner->session->refusal()==Lockstep::Refusal::Version,"different builds: both sides learn why");
    }
    {
        auto j=options(false);j.rules=1;Two two(27413,options(true),j);two.host->link->punch({{"127.0.0.1",9,false}});two.connect(3s);
        check(two.host->session->refusal()==Lockstep::Refusal::Rules && two.joiner->session->refusal()==Lockstep::Refusal::Rules,"different settings, with a reply code: both sides learn why");
    }
    { // A joiner from before the greeting number, then a host from before it.
        Side host(hostUdp(27414),options(true));Stranger old("127.0.0.1",27414);
        old.send(Bytes(1).put(7,8).put(0,4).put(0,4).b);host.connect(300ms);
        const auto told=old.receive(500);
        check(host.session->refusal()==Lockstep::Refusal::Version && told.size()>=6 && told[4]==4 && told[5]==2,"an older joiner and this host learn why");
        Stranger old_host("127.0.0.1",1);sockaddr_in at{};sockets::Length size=sizeof at;getsockname(old_host.s,reinterpret_cast<sockaddr*>(&at),&size);
        Side joiner(joinUdp("127.0.0.1",ntohs(at.sin_port)),options(false));
        std::thread t([&]{joiner.connect(2s);});
        sockaddr_in from{};size=sizeof from;char buffer[1500];
        ::recvfrom(old_host.s,buffer,sizeof buffer,0,reinterpret_cast<sockaddr*>(&from),&size);old_host.to=from;old_host.send(Bytes(4).put(2,1).b);t.join();
        check(joiner.session->refusal()==Lockstep::Refusal::Version,"this joiner learns why from an older host");
    }
}

void battle() {
    Two two(27415);two.connect();two.play(30);
    std::atomic<bool> stop{false};std::atomic<std::uint64_t> sent{0};
    std::thread flood([&] { // Greetings, goodbyes, inputs with a wrong number, noise; from another address, as fast as it goes.
        Stranger other("127.0.0.2",27415);
        const std::vector<std::vector<std::uint8_t>> packets{hello(42,5),hello(7,5),Bytes(4).put(0,1).put(12345,8).b,Bytes(4).put(0,1).b,
            inputs(12345,1000,30,32,60,0x7000),inputs(0,1000,30,32,0,0x7000),Bytes(5).put(2,1).put(0,2).put(5,8).put(5,8).b,{'x','y'},std::vector<std::uint8_t>(1400,0xAA)};
        while(!stop)for(const auto& p:packets) {other.send(p);++sent;}
    });
    two.play(300);stop=true;flood.join();
    std::printf("  flood: %llu packets in %.1f s; waits %llu fields, %.0f ms\n",(unsigned long long)sent,two.host->seconds,(unsigned long long)two.host->session->waits(),two.host->session->waitedSeconds()*1000);
    check(two.alike(330) && two.host->seconds<6.5,"a flood with greetings, goodbyes and wrong numbers does not disturb a battle");
    // The joiner's game stops; somebody greets on, and it is started again.
    std::atomic<bool> done{false};
    std::thread greets([&]{Stranger other("127.0.0.2",27415);while(!done) {other.send(hello(42,5));std::this_thread::sleep_for(20ms);}});
    Side again(joinUdp("127.0.0.1",27415),options(false));
    std::thread t([&]{again.connect(3s);});
    two.host->play(600);done=true;greets.join();t.join();
    check(two.host->session->ending()==Lockstep::Ending::Silent && two.host->seconds<2.5,"greetings do not keep a dead session alive");
    check(!again.connected,"a joiner started again does not take over a running battle, and does not hang");
}

// A joiner made by hand, which knows the session's number and misbehaves.
void limits() {
    Side host(hostUdp(27416),options(true));Stranger mine("127.0.0.1",27416);
    std::uint64_t session=0;
    std::thread t([&]{host.connect(2s);});
    mine.send(hello(42,9));const auto welcome=mine.receive(1000);
    if(welcome.size()==38)std::memcpy(&session,&welcome[30],8);
    mine.send(Bytes(5).put(2,1).put(10,2).put(9,8).put(session,8).b);t.join();
    check(host.connected,"a joiner made by hand gets in");
    std::uint32_t stamp=1;
    for(unsigned n=0;n<200;++n) {mine.send(inputs(session,~0u,2+32*n,32,60*(n+1),stamp++));mine.send(inputs(session,0,0xFFFFFFF0u,255,~0u-n*7-1,stamp++));}
    host.play(5);
    host.play(200);
    // Two fields of its own delay past what it was sent, whatever it claims: then the host waits, and ends when it hears no more.
    check(host.session->ending()==Lockstep::Ending::Silent && host.session->fieldsPlayed()<=10,"inputs from far ahead are not kept");
    std::printf("  played %u fields of 6,400 sent\n",host.session->fieldsPlayed());
}

void moving() { // The joiner's packets come from another port from field 60 on.
    // A relay at 27418 stands between the two; its side to the host changes.
    Side host(hostUdp(27419),options(true));
    const SOCKET front=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);sockaddr_in at{};at.sin_family=AF_INET;at.sin_port=htons(27418);inet_pton(AF_INET,"127.0.0.1",&at.sin_addr);
    ::bind(front,reinterpret_cast<sockaddr*>(&at),sizeof at);sockets::ignoreRefusals(front);
    std::atomic<bool> stop{false},moved{false};
    std::thread relay([&] {
        Stranger a("127.0.0.1",27419),b("127.0.0.3",27419);sockaddr_in back{};
        while(!stop) {
            WSAPOLLFD p[3]={{front,POLLRDNORM,0},{a.s,POLLRDNORM,0},{b.s,POLLRDNORM,0}};
            if(sockets::poll(p,3,20)<=0)continue;
            char d[1500];
            if(p[0].revents&POLLRDNORM) {
                sockets::Length size=sizeof back;const int n=int(::recvfrom(front,d,sizeof d,0,reinterpret_cast<sockaddr*>(&back),&size));
                if(n>0)(moved?b:a).send({d,d+n});
            }
            for(int k=1;k<3;++k)if(p[k].revents&POLLRDNORM) {
                const int n=int(::recv(p[k].fd,d,sizeof d,0));
                if(n>0 && (k==2)==moved)::sendto(front,d,n,0,reinterpret_cast<sockaddr*>(&back),sizeof back); // The old way is closed.
            }
        }
    });
    Side joiner(joinUdp("127.0.0.1",27418),options(false));
    std::thread t([&]{joiner.connect(5s);joiner.play(60);moved=true;joiner.play(120);});
    host.connect(5s);host.play(180);t.join();stop=true;relay.join();closesocket(front);
    check(host.ended.empty() && joiner.ended.empty() && host.played==180 && joiner.played==180 && !host.wrong && !joiner.wrong,"a player whose own address changes stays");
}

void starting() {
    {
        Two two(27420);two.connect();
        std::thread t([&]{std::this_thread::sleep_for(2500ms);two.joiner->play(60);});two.host->play(60);t.join(); // Longer than the usual silence.
        check(two.alike(60),"a slower PC that starts its renderer longer than the silence allowed gets in");
    }
    {
        Two two(27421);two.connect();const auto begin=Clock::now();two.host->play(60);
        check(two.host->session->ending()==Lockstep::Ending::Silent && Clock::now()-begin>3900ms && Clock::now()-begin<4600ms,"one that never starts ends it all the same");
    }
    {
        Two two(27422);two.connect();two.play(30);two.joiner.reset();const auto begin=Clock::now();two.host->play(60);
        check(two.host->session->ending()==Lockstep::Ending::Left && Clock::now()-begin<500ms,"a player who leaves is noticed at once");
    }
    { // One side stands still (menu, a dragged window) and only keeps the connection.
        Two two(27423);two.connect();two.play(30);
        std::thread t([&]{for(int n=0;n<30;++n) {std::this_thread::sleep_for(100ms);two.joiner->session->keepAlive();}two.joiner->play(60);});two.host->play(60);t.join();
        check(two.alike(90),"a side that only keeps the connection for longer than the silence stays");
    }
    { // A bad line.
        auto line=NetworkSimulation{40ms,10ms,10};
        Two two(27424);two.host=nullptr;two.joiner=nullptr;
        two.host=std::make_unique<Side>(simulateNetwork(hostUdp(27424),line),options(true));auto o=options(true);o.delay=0;two.host->session=std::make_unique<Lockstep>(*two.host->link,o);
        two.joiner=std::make_unique<Side>(simulateNetwork(joinUdp("127.0.0.1",27424),line),options(false));
        two.connect();two.play(300);
        std::printf("  delay %u, round trip %.0f ms\n",two.host->session->delay(),two.host->session->roundTripMs());
        check(two.alike(300),"80 ms, 10% of the packets lost: alike");
    }
}
}

int main() {
    if(!sockets::start())return 1;
    waiting();battle();limits();moving();starting();
    sockets::end();
    std::printf("%u checks, %u failed\n",checked,failed);
    return failed?1:0;
}
