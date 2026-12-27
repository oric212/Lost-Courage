#include "host/net_lockstep.h"
#include "host/connection_code.h"
#include "host/sockets.h"
#include "host/stun.h"
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstring>
#include <deque>
#include <iostream>
#include <random>
#include <thread>

// Packets: "BT2L", a kind byte, then little-endian fields. The greeting is the joiner's random number, the session the host's.
// 1 hello (joiner, every 100 ms): program u64, rules u32, stamp u32, greeting u64.
// 2 welcome (host, to each hello): program u64, rules u32, delay u8 (0: the joiner chooses it), the hello's stamp u32,
//   greeting u64, session u64.
// 5 start (joiner, every 50 ms until answered): delay u8, round trip ms u16, greeting u64, session u64.
// 6 go (host, to each start): delay u8, session u64.
// 3 inputs: session u64, fields of the other player's input held u32, first field u32, count u8, count inputs of 6 bytes
//   (buttons u16, sticks RX RY LX LY), the sender's latest drift check: field u32 (none: all ones), hash u64; then
//   the sender's stamp u32, the other side's latest stamp u32 and how many ms ago it came u16 (none: all ones).
// 4 bye: why u8 (0 left, 1 the games went apart, 2 a different program, 3 different gameplay settings, 4 silence), then the
//   session u64, or to a refused hello its greeting.
// A hello's program and a bye's reason stay where they are: builds from before the greeting still learn that they differ.
// Lost packets heal by themselves: every inputs packet repeats what the other side has not confirmed.

namespace {
using Clock=std::chrono::steady_clock;
constexpr std::array<std::uint8_t,4> magic{'B','T','2','L'};
enum Kind : std::uint8_t {Hello=1,Welcome=2,Inputs=3,Bye=4,Start=5,Go=6};
enum Why : std::uint8_t {Left=0,Apart=1,Different=2,Rules=3,Silent=4};
constexpr std::uint32_t no_check=0xFFFFFFFFu;
constexpr std::uint16_t no_stamp=0xFFFF;
constexpr unsigned max_inputs=32; // Per packet: more than the two sides can be apart (twice the delay).
constexpr auto resend=std::chrono::milliseconds(10),greet=std::chrono::milliseconds(100),restart=std::chrono::milliseconds(50);
constexpr unsigned max_waiting=512; // Packets taken at a time: a flood must not hold the game.
constexpr double field_ms=1001.0/60.0;

struct Writer {
    std::vector<std::uint8_t> bytes;
    explicit Writer(Kind kind) {bytes.assign(magic.begin(),magic.end());bytes.push_back(kind);}
    void u8(std::uint8_t v) {bytes.push_back(v);}
    void u16(std::uint16_t v) {u8(std::uint8_t(v));u8(std::uint8_t(v>>8));}
    void u32(std::uint32_t v) {u16(std::uint16_t(v));u16(std::uint16_t(v>>16));}
    void u64(std::uint64_t v) {u32(std::uint32_t(v));u32(std::uint32_t(v>>32));}
};
struct Reader {
    std::span<const std::uint8_t> bytes;std::size_t at=5;bool ok=true;
    std::uint64_t take(unsigned size) {
        if(at+size>bytes.size()) {ok=false;return 0;}
        std::uint64_t v=0;for(unsigned n=0;n<size;++n)v|=std::uint64_t(bytes[at+n])<<(8*n);
        at+=size;return v;
    }
    std::uint8_t u8() {return std::uint8_t(take(1));}
    std::uint16_t u16() {return std::uint16_t(take(2));}
    std::uint32_t u32() {return std::uint32_t(take(4));}
    std::uint64_t u64() {return take(8);}
};
std::optional<Kind> kindOf(std::span<const std::uint8_t> packet) {
    if(packet.size()<5 || !std::equal(magic.begin(),magic.end(),packet.begin()))return std::nullopt;
    return Kind(packet[4]);
}
// SipHash-2-4 of one number (Aumasson and Bernstein, 2012): without the key its results cannot be foretold.
std::uint64_t keyed(const std::array<std::uint64_t,2>& key,std::uint64_t value) {
    std::uint64_t a=key[0]^0x736F6D6570736575ull,b=key[1]^0x646F72616E646F6Dull,c=key[0]^0x6C7967656E657261ull,d=key[1]^0x7465646279746573ull;
    const auto rounds=[&](unsigned count) {
        while(count--) {
            a+=b;b=std::rotl(b,13)^a;a=std::rotl(a,32);c+=d;d=std::rotl(d,16)^c;
            a+=d;d=std::rotl(d,21)^a;c+=b;b=std::rotl(b,17)^c;c=std::rotl(c,32);
        }
    };
    for(const std::uint64_t word:{value,std::uint64_t(8)<<56}) {d^=word;rounds(2);a^=word;}
    c^=0xFF;rounds(4);
    return a^b^c^d;
}
std::uint64_t randomNumber() {std::random_device random;return std::uint64_t(random())<<32|random();}
std::string why(Why reason,const std::string& rule_names) {
    switch(reason) {
    case Apart: return "the two games went apart (found by the other player)";
    case Different: return "the other player runs a different build of the game";
    case Rules: return rule_names;
    case Silent: return "the other player's game heard nothing from this one any more";
    default: return "the other player left the session";
    }
}
}

namespace {
Lockstep::Ending endingOf(std::uint8_t reason) {
    return reason==Apart?Lockstep::Ending::Apart:reason==Silent?Lockstep::Ending::Silent:Lockstep::Ending::Left;
}
}

Lockstep::Lockstep(LockstepTransport& transport,const LockstepOptions& options):transport_(transport),options_(options),made_(Clock::now()) {
    if(options.host && options.delay>max_delay)throw std::runtime_error("Online session: the input delay is 1 to "+std::to_string(max_delay)+" fields, or 0 to choose it");
    greeted_=made_-greet;
    if(options.host)secret_={randomNumber(),randomNumber()};else greeting_=randomNumber();
}

Lockstep::~Lockstep() {leave();}

void Lockstep::leave() {
    if(ended_ || !(connected_ || starting_))return; // Starting: the host may have begun already.
    ended_=true;
    Writer bye(Bye);bye.u8(Left);bye.u64(session_);
    for(int n=0;n<3;++n)transport_.send(bye.bytes);
}

std::uint32_t Lockstep::now() const {
    return std::uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-made_).count());
}

unsigned Lockstep::delayFor(double round_trip_ms,double spread_ms) {
    const double one_way=round_trip_ms/2+spread_ms/2+2;
    return std::clamp(unsigned(std::ceil(one_way/field_ms))+1,1u,max_delay);
}

bool Lockstep::connect(std::chrono::milliseconds timeout) {
    if(connected_)return true;
    const auto begin=Clock::now();
    // A greeting that does not match ends both sides' attempts, each saying why.
    const auto refused=[&](Why reason) {
        ended_=true;refusal_=reason==Rules?Refusal::Rules:Refusal::Version;throw std::runtime_error("Online session: "+why(reason,options_.rule_names));
    };
    while(!connected_) {
        // Once greetings are answered, both sides stay here until the session starts (or the other side falls silent for
        // a second): a caller that polls between drawing its window (a player's game: 30 ms of every 50) would otherwise
        // leave greetings and answers unread for up to 20 ms, which the round trip and its spread would count.
        // The hold lasts 3 s at most (six answers take 2 s at a 300 ms round trip): when only one direction gets through
        // (the joiner reached the host, the host's answers not the joiner, as before the host takes the reply code that
        // opens its way back), the joiner greets on and the host's window froze here for good, unable to take that
        // reply (the user, 2026-11-12: it froze while entering the reply code).
        bool exchanging=exchanged_ && Clock::now()-*exchanged_<std::chrono::seconds(1);
        if(!exchanging)hold_began_.reset();
        else if(!hold_began_)hold_began_=Clock::now();
        else if(Clock::now()-*hold_began_>max_hold)exchanging=false;
        if(Clock::now()-begin>timeout && !exchanging)return false;
        if(!options_.host && Clock::now()-greeted_>=(starting_?restart:greet)) {
            // No answer for long: the host is starting its renderer (it answers after that), or was started again and does not
            // know this session's number (it answers the greeting).
            const bool long_ago=starting_ && Clock::now()-*exchanged_>max_hold;
            if(starting_) {Writer out(Start);out.u8(std::uint8_t(*starting_));out.u16(std::uint16_t(std::min(rtt_ms_,65000.0)));out.u64(greeting_);out.u64(session_);transport_.send(out.bytes);}
            if(!starting_ || long_ago) {Writer hello(Hello);hello.u64(options_.program);hello.u32(options_.rules);hello.u32(now());hello.u64(greeting_);transport_.send(hello.bytes);}
            greeted_=Clock::now();
        }
        const auto packet=transport_.receive(std::chrono::milliseconds(10));
        if(!packet)continue;
        const auto kind=kindOf(packet->bytes);
        if(!kind)continue;
        Reader in{packet->bytes};
        if(*kind==Bye) {
            const auto reason=Why(in.u8());
            if(options_.host || !in.ok || (reason!=Different && reason!=Rules))continue;
            const auto greeting=in.u64();
            // A host of a build from before the greeting sends none; only the first answer can be such a one.
            if(in.ok?greeting==greeting_:reason==Different && !exchanged_)refused(reason);
            continue;
        }
        if(options_.host && *kind==Hello) {
            const auto program=in.u64();const auto rules=in.u32();const auto stamp=in.u32();
            if(!in.ok)continue;
            const auto greeting=in.u64(); // 0 from a build before it, which differs.
            const bool expected=transport_.expected(packet->from);
            if(program!=options_.program || rules!=options_.rules) {
                // Whoever greets learns why. This side's wait ends only when it can be the player awaited: not from an address
                // that their reply code does not name, nor while another's greetings are being answered.
                const Why reason=program!=options_.program?Different:Rules;
                const bool ends=expected && !(exchanged_ && Clock::now()-*exchanged_<std::chrono::seconds(1));
                Writer bye(Bye);bye.u8(reason);bye.u64(greeting);
                for(int n=0;n<(ends?3:1);++n)transport_.answer(bye.bytes,packet->from); // As leave(): one may be lost, and the other player would wait on without a reason.
                if(ends)refused(reason);
                continue;
            }
            if(!in.ok)continue;
            Writer welcome(Welcome);welcome.u64(options_.program);welcome.u32(options_.rules);welcome.u8(std::uint8_t(options_.delay));
            welcome.u32(stamp);welcome.u64(greeting);welcome.u64(sessionFor(greeting));
            transport_.answer(welcome.bytes,packet->from);
            if(expected)exchanged_=Clock::now();
        } else if(options_.host && *kind==Start) {
            const unsigned delay=in.u8();const unsigned rtt=in.u16();const auto greeting=in.u64(),session=in.u64();
            if(!in.ok || !delay || delay>max_delay || (options_.delay && delay!=options_.delay) || session!=sessionFor(greeting))continue;
            session_=session;transport_.settle(packet->from);rtt_ms_=rtt;start(delay);
            Writer go(Go);go.u8(std::uint8_t(delay));go.u64(session_);
            for(int n=0;n<3;++n)transport_.send(go.bytes); // The next answer comes only when this side's renderer has started.
        } else if(!options_.host && *kind==Welcome) {
            const auto program=in.u64();const auto rules=in.u32();const unsigned delay=in.u8();const auto echo=in.u32();
            const auto greeting=in.u64(),session=in.u64();
            if(!in.ok || greeting!=greeting_ || program!=options_.program || rules!=options_.rules)continue; // The host refuses by itself.
            if(delay>max_delay)throw std::runtime_error("Online session: the host's input delay is outside 1 to "+std::to_string(max_delay));
            if(session!=session_) { // The first answer, or a host that was started again meanwhile.
                session_=session;transport_.settle(packet->from);
                samples_.clear();exchanged_.reset();starting_.reset();
            }
            if(starting_)continue;
            // The first answer may have waited for the host's window loop (and this side's) and is not counted; the next
            // greetings go at once, both sides now reading without pause (above).
            if(exchanged_)samples_.push_back(double(now()-echo));
            exchanged_=Clock::now();greeted_=Clock::now()-greet;
            if(samples_.size()<rtt_samples)continue;
            // The fastest answer is the link's own round trip; the middle one's lead over it is its spread. (A host that
            // answers between drawing its waiting screen adds tens of milliseconds to some answers: measured on one PC,
            // the slowest answers chose 3 fields where 2 were enough.)
            auto sorted=samples_;std::sort(sorted.begin(),sorted.end());
            rtt_ms_=sorted.front();
            starting_=delay?delay:delayFor(rtt_ms_,sorted[sorted.size()/2]-sorted.front());
            greeted_=Clock::now()-restart; // Start at once.
        } else if(!options_.host && starting_ && (*kind==Go || *kind==Inputs)) {
            if(*kind==Go)in.u8();
            if(in.u64()!=session_ || !in.ok)continue;
            start(*starting_); // The host started (an inputs packet: its answer was lost).
            if(*kind==Inputs)handle(*packet);
        }
    }
    return true;
}

void Lockstep::start(unsigned delay) {
    // The first `delay` fields are neutral on both machines; each side knows the other's.
    delay_=delay;connected_=true;
    local_.assign(delay_,PadInput{});remote_.assign(delay_,PadInput{});peer_has_=delay_;
    heard_=Clock::now();
}

std::uint64_t Lockstep::sessionFor(std::uint64_t greeting) const {return keyed(secret_,greeting);}

void Lockstep::takeWaiting() {
    for(unsigned n=0;n<max_waiting;++n) {
        const auto packet=transport_.receive(std::chrono::milliseconds(0));
        if(!packet)return;
        handle(*packet);
    }
}

void Lockstep::checkSilence() {
    const auto limit=has_peer_stamp_?options_.silence:options_.first_silence;
    if(Clock::now()-heard_>limit)stop("no word from the other player for "+std::to_string(limit.count()/1000)+" s",Silent);
}

std::array<PadInput,2> Lockstep::field(const PadInput& local,std::uint64_t check) {
    if(!connected_ || ended_)throw std::logic_error("Lockstep::field outside a session");
    takeWaiting();
    if(field_%check_interval==0) {
        last_check_={field_,check};
        if(const auto theirs=peer_checks_.find(field_);theirs!=peer_checks_.end()) {compareCheck(field_,check,theirs->second);peer_checks_.erase(theirs);}
        else checks_[field_]=check;
        while(checks_.size()>8)checks_.erase(checks_.begin()); // The other side sends each of its own for 60 fields.
    }
    local_.push_back(local);
    sendInputs();
    last_wait_=0;
    if(remote_.size()<=field_) {
        ++waits_;
        const auto begin=Clock::now();auto sent=begin,told=begin;
        while(remote_.size()<=field_) {
            if(const auto packet=transport_.receive(resend))handle(*packet);
            const auto now=Clock::now();
            if(now-sent>=resend) {sendInputs();sent=now;}
            checkSilence();
            if(options_.waiting && now-told>=std::chrono::milliseconds(100)) {told=now;options_.waiting(std::chrono::duration<double>(now-begin).count());}
        }
        last_wait_=std::chrono::duration<double>(Clock::now()-begin).count();
        waited_+=last_wait_;
    }
    const PadInput mine=local_[field_],theirs=remote_[field_];
    ++field_;
    return options_.host?std::array<PadInput,2>{mine,theirs}:std::array<PadInput,2>{theirs,mine};
}

void Lockstep::keepAlive() {
    if(!connected_ || ended_)return;
    takeWaiting();
    checkSilence();
    sendInputs();
}

void Lockstep::sendInputs() {
    Writer out(Inputs);out.u64(session_);
    const unsigned first=std::min<unsigned>(peer_has_,unsigned(local_.size()));
    const unsigned count=std::min<unsigned>(unsigned(local_.size())-first,max_inputs);
    out.u32(unsigned(remote_.size()));out.u32(first);out.u8(std::uint8_t(count));
    for(unsigned n=0;n<count;++n) {
        const auto& input=local_[first+n];out.u16(input.pressed);
        for(const auto stick:input.sticks)out.u8(stick);
    }
    out.u32(last_check_?last_check_->first:no_check);out.u64(last_check_?last_check_->second:0);
    out.u32(now());
    if(has_peer_stamp_) {
        out.u32(peer_stamp_);
        out.u16(std::uint16_t(std::min<long long>(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-peer_stamp_at_).count(),no_stamp-1)));
    } else {out.u32(0);out.u16(no_stamp);}
    transport_.send(out.bytes);
}

// A packet while the session runs. Only those with its number count; a greeting (the other player started again, or a
// stranger) is not answered.
void Lockstep::handle(const LockstepPacket& packet) {
    const auto kind=kindOf(packet.bytes);
    if(!kind)return; // Not ours.
    Reader in{packet.bytes};
    switch(*kind) {
    case Start: { // The joiner missed the go.
        in.u8();in.u16();in.u64();
        if(!options_.host || in.u64()!=session_ || !in.ok)return;
        Writer go(Go);go.u8(std::uint8_t(delay_));go.u64(session_);transport_.answer(go.bytes,packet.from);
        return;
    }
    case Inputs: {
        if(in.u64()!=session_)return;
        const unsigned has=in.u32(),first=in.u32(),count=in.u8();
        if(!in.ok || count>max_inputs)return;
        std::array<PadInput,max_inputs> inputs;
        for(unsigned n=0;n<count;++n) {inputs[n].pressed=in.u16();for(auto& stick:inputs[n].sticks)stick=in.u8();}
        const unsigned check_field=in.u32();const std::uint64_t check=in.u64();
        const auto stamp=in.u32();const auto echo=in.u32();const auto held=in.u16();
        if(!in.ok)return;
        peer_has_=std::max(peer_has_,std::min<unsigned>(has,unsigned(local_.size())));
        // The other game cannot be further than the inputs it had from here: what lies beyond its own delay is not kept.
        const std::size_t furthest=local_.size()+delay_;
        for(unsigned n=0;n<count;++n)if(std::size_t(first)+n==remote_.size() && remote_.size()<furthest)remote_.push_back(inputs[n]);
        if(check_field!=no_check) {
            if(const auto mine=checks_.find(check_field);mine!=checks_.end()) {compareCheck(check_field,mine->second,check);checks_.erase(mine);}
            else if(check_field>=field_ && check_field<local_.size() && check_field%check_interval==0)peer_checks_[check_field]=check; // Not reached here yet.
        }
        if(!has_peer_stamp_ || std::int32_t(stamp-peer_stamp_)>0) {
            // Newer than all before: the other game goes on, and from here (a router may have given it another address).
            peer_stamp_=stamp;heard_=peer_stamp_at_=Clock::now();has_peer_stamp_=true;
            transport_.settle(packet.from);
        }
        if(held!=no_stamp) {
            const double sample=double(std::int32_t(now()-echo-held));
            if(sample>=0 && sample<10000)rtt_ms_=rtt_ms_>0?rtt_ms_*0.9+sample*0.1:sample;
        }
        return;
    }
    case Bye: {
        const auto reason=Why(in.u8());
        if(in.u64()!=session_ || !in.ok)return;
        ended_=true;ending_=endingOf(reason);
        throw std::runtime_error("Online session: "+why(reason,options_.rule_names)+" at field "+std::to_string(field_));
    }
    default: return;
    }
}

void Lockstep::compareCheck(unsigned field,std::uint64_t mine,std::uint64_t theirs) {
    if(mine!=theirs)stop("the two games went apart by field "+std::to_string(field)+" (their requests to the game's services differ)",Apart);
    ++checks_compared_;
}

void Lockstep::stop(const std::string& reason,std::uint8_t reason_code) {
    ended_=true;ending_=endingOf(reason_code);
    Writer bye(Bye);bye.u8(reason_code);bye.u64(session_);
    for(int n=0;n<3;++n)transport_.send(bye.bytes);
    throw std::runtime_error("Online session: "+reason);
}

LockstepAddress parseLockstepAddress(std::string_view text) {
    const auto port=[&](std::string_view digits) {
        unsigned value=0;
        const auto [end,error]=std::from_chars(digits.data(),digits.data()+digits.size(),value);
        if(error!=std::errc{} || end!=digits.data()+digits.size() || !value || value>65535)throw std::runtime_error("BT2_NET: the port is 1 to 65535: "+std::string(text));
        return std::uint16_t(value);
    };
    LockstepAddress address;
    if(text.starts_with("host:")) {address.port=port(text.substr(5));return address;}
    if(text.starts_with("join:")) {
        const auto rest=text.substr(5);const auto colon=rest.rfind(':');
        address.host=false;
        if(colon==std::string_view::npos)
            if(auto targets=connection_code::readAll(rest);!targets.empty()) {
                address.address=targets[0].address;address.port=targets[0].port;address.targets=std::move(targets);
                return address;
            }
        if(colon==std::string_view::npos || !colon)throw std::runtime_error("BT2_NET: join:<address>:<port>: "+std::string(text));
        address.address=std::string(rest.substr(0,colon));address.port=port(rest.substr(colon+1));
        address.targets={{address.address,address.port}};
        return address;
    }
    throw std::runtime_error("BT2_NET is host:<port>, join:<address>:<port> or join:<code>: "+std::string(text));
}

NetworkSimulation parseNetworkSimulation(std::string_view text) {
    NetworkSimulation simulation;
    while(!text.empty()) {
        const auto comma=text.find(',');const auto part=text.substr(0,comma);
        text=comma==std::string_view::npos?std::string_view{}:text.substr(comma+1);
        const auto equals=part.find('=');
        unsigned value=0;
        const auto digits=equals==std::string_view::npos?std::string_view{}:part.substr(equals+1);
        const auto [end,error]=std::from_chars(digits.data(),digits.data()+digits.size(),value);
        if(digits.empty() || error!=std::errc{} || end!=digits.data()+digits.size())throw std::runtime_error("BT2_NET_SIM: latency=<ms>,jitter=<ms>,loss=<percent>: "+std::string(part));
        const auto name=part.substr(0,equals);
        if(name=="latency")simulation.latency=std::chrono::milliseconds(value);
        else if(name=="jitter")simulation.jitter=std::chrono::milliseconds(value);
        else if(name=="loss") {
            if(value>50)throw std::runtime_error("BT2_NET_SIM: loss is 0 to 50 percent");
            simulation.loss_every=value?100/value:0;
        }
        else throw std::runtime_error("BT2_NET_SIM: latency=<ms>,jitter=<ms>,loss=<percent>: "+std::string(part));
    }
    return simulation;
}

namespace {
class SimulatedNetwork final : public LockstepTransport {
public:
    SimulatedNetwork(std::unique_ptr<LockstepTransport> inner,const NetworkSimulation& simulation):inner_(std::move(inner)),simulation_(simulation) {}
    void send(std::span<const std::uint8_t> packet) override {inner_->send(packet);}
    void answer(std::span<const std::uint8_t> packet,const LockstepSource& to) override {inner_->answer(packet,to);}
    void settle(const LockstepSource& peer) override {inner_->settle(peer);}
    bool expected(const LockstepSource& from) const override {return inner_->expected(from);}
    std::vector<connection_code::Address> publicAddresses() const override {return inner_->publicAddresses();}
    bool findingAddresses() const override {return inner_->findingAddresses();}
    void punch(const std::vector<connection_code::Address>& to) override {inner_->punch(to);}
    std::optional<LockstepPacket> receive(std::chrono::milliseconds timeout) override {
        const auto deadline=Clock::now()+timeout;
        while(true) {
            for(unsigned n=0;n<max_waiting;++n) {auto packet=inner_->receive(std::chrono::milliseconds(0));if(!packet)break;hold(std::move(*packet));}
            const auto now=Clock::now();
            if(!held_.empty() && held_.front().first<=now) {auto packet=std::move(held_.front().second);held_.pop_front();return packet;}
            if(now>=deadline)return std::nullopt;
            const auto until=held_.empty()?deadline:std::min(deadline,held_.front().first);
            if(auto packet=inner_->receive(std::chrono::duration_cast<std::chrono::milliseconds>(until-now)))hold(std::move(*packet));
        }
    }
private:
    std::unique_ptr<LockstepTransport> inner_;NetworkSimulation simulation_;
    std::deque<std::pair<Clock::time_point,LockstepPacket>> held_;
    std::mt19937 random_{7};unsigned received_=0;
    // A packet that came: lost, or held until its time (never before the one ahead of it).
    void hold(LockstepPacket packet) {
        if(held_.size()>=4096)return;
        if(simulation_.loss_every && ++received_%simulation_.loss_every==0)return;
        auto due=Clock::now()+simulation_.latency;
        if(simulation_.jitter.count())due+=std::chrono::milliseconds(std::uniform_int_distribution<long long>(-simulation_.jitter.count(),simulation_.jitter.count())(random_));
        if(!held_.empty())due=std::max(due,held_.back().first);
        held_.emplace_back(due,std::move(packet));
    }
};
}

std::unique_ptr<LockstepTransport> simulateNetwork(std::unique_ptr<LockstepTransport> inner,const NetworkSimulation& simulation) {
    return std::make_unique<SimulatedNetwork>(std::move(inner),simulation);
}

namespace {
// Reaching the other side without an open port (docs/plans/online/ONLINE_BATTLE_PLAN.md, "Without an open port";
// the method of Tailscale's "How NAT traversal works", 2020). An IPv6 address or an IPv4 one behind a router that
// keeps one port for every destination ("easy") is sent to exactly. A router that gives each destination a new port
// ("hard") is met by the birthday technique: the hard side opens `hard_ports` sockets that each send to the easy side,
// so its router holds that many mappings, and the easy side sends to random ports of the hard side's address, each
// send also opening its own router for that port; a send that lands on one of the mappings gets through both ways.
// With 256 mappings, 1,024 probes find one 98% of the time, 2,048 99.9%; at 250 a second that is 4 and 8 seconds.
// Two hard sides almost never meet this way.
class UdpTransport final : public LockstepTransport {
public:
    static constexpr unsigned hard_ports=256,probes_per_tick=25; // A tick is 100 ms: 250 probes a second.
    // One IPv6 socket that also carries IPv4 (as ::ffff:a.b.c.d), so both kinds of address work without a second port.
    UdpTransport(bool host,const std::vector<connection_code::Address>& targets,std::uint16_t port,bool stun,bool hard):host_(host),made_(Clock::now()) {
        if(!sockets::start())throw std::runtime_error("Online session: the network did not start");
        started_=true;
        main_=openSocket(host?port:0);
        if(main_==INVALID_SOCKET)throw error("port "+std::to_string(port)+" cannot be opened (another program may use it)");
        sockaddr_in6 local{};sockets::Length size=sizeof local;getsockname(main_,reinterpret_cast<sockaddr*>(&local),&size);
        port_=ntohs(local.sin6_port);
        for(const auto& t:targets) {
            Target at{};at.hard=t.changes_port;
            if(resolve(t.address,t.port,at.at))targets_.push_back(at);
        }
        if(!host && targets_.empty())throw error("the host's address is not found");
        if(hard)v4_=connection_code::Address{"127.0.0.1",port_,true};
        if(stun) {
            // Two public STUN servers: the port each saw tells whether the router keeps one port for every destination.
            for(const auto& [name,server_port]:{std::pair<const char*,std::uint16_t>{"stun.l.google.com",19302},{"stun.cloudflare.com",3478}}) {
                sockaddr_in6 server{};
                if(resolve(name,server_port,server,AF_INET))stun_servers_.push_back(server);
            }
            stun_ports_.assign(stun_servers_.size(),0);
            std::random_device random;
            for(auto& byte:transaction_)byte=std::uint8_t(random());
            random_.seed(random());
            ipv6_=globalIpv6();
        }
    }
    ~UdpTransport() override {
        closeExtras(INVALID_SOCKET);
        if(main_!=INVALID_SOCKET)closesocket(main_);
        if(started_)sockets::end();
    }
    void send(std::span<const std::uint8_t> packet) override {
        if(has_peer_) {answer(packet,peer_);return;}
        // The joiner greets the host's addresses; while STUN is asked (at most 2 s) it waits, since whether its own
        // router changes ports decides how it reaches the host.
        if(host_ || (stunAsking() && Clock::now()-made_<std::chrono::seconds(2)))return;
        if(reach_.empty())startReaching(targets_,std::vector<std::uint8_t>(packet.begin(),packet.end()));
        else payload_.assign(packet.begin(),packet.end());
        tend(); // Out at once (every 100 ms at most).
    }
    void answer(std::span<const std::uint8_t> packet,const LockstepSource& to) override {
        sockaddr_in6 at{};at.sin6_family=AF_INET6;at.sin6_port=htons(to.port);at.sin6_scope_id=to.scope;
        std::memcpy(&at.sin6_addr,to.address.data(),to.address.size());
        sendFrom(SOCKET(to.socket),at,packet);
    }
    void settle(const LockstepSource& peer) override {
        if(has_peer_ && peer==peer_)return;
        std::cerr<<"Online session: "<<(has_peer_?"the other player's address changed to ":host_?"the other player answers from ":"the host answered from ")<<text(peer)
                 <<(SOCKET(peer.socket)==main_?"":" (on one of the opened ports)")<<std::endl;
        peer_=peer;has_peer_=true;reach_.clear();
        closeExtras(SOCKET(peer.socket));
    }
    bool expected(const LockstepSource& from) const override {
        return expected_.empty() || std::any_of(expected_.begin(),expected_.end(),[&](const Target& t){return sameAddress(from,t.at);});
    }
    std::vector<connection_code::Address> publicAddresses() const override {
        std::vector<connection_code::Address> out;
        if(v4_)out.push_back(*v4_);
        if(!ipv6_.empty())out.push_back({ipv6_,port_});
        return out;
    }
    bool findingAddresses() const override {return stunAsking();}
    void punch(const std::vector<connection_code::Address>& to) override {
        std::vector<Target> targets;
        for(const auto& a:to) {Target at{};at.hard=a.changes_port;if(resolve(a.address,a.port,at.at))targets.push_back(at);}
        expected_=targets;
        if(!has_peer_)startReaching(targets,std::vector<std::uint8_t>(punch_magic.begin(),punch_magic.end()));
    }
    std::optional<LockstepPacket> receive(std::chrono::milliseconds timeout) override {
        const auto deadline=Clock::now()+timeout;
        for(unsigned late=0;;) {
            tend();
            // Waits in short slices, so STUN, punches and probes keep going while a field or the connection waits.
            const auto left=std::chrono::duration_cast<std::chrono::milliseconds>(std::max(std::min(deadline-Clock::now(),
                Clock::duration(std::chrono::milliseconds(50))),Clock::duration::zero()));
            std::vector<WSAPOLLFD> polled;
            polled.push_back({main_,POLLRDNORM,0});
            for(const SOCKET s:extras_)polled.push_back({s,POLLRDNORM,0});
            if(sockets::poll(polled.data(),polled.size(),int(left.count()))<=0) {
                if(Clock::now()>=deadline)return std::nullopt;
                continue;
            }
            for(const auto& p:polled) {
                if(!(p.revents&POLLRDNORM))continue;
                if(auto packet=take(p.fd))return packet;
            }
            if(Clock::now()>=deadline && ++late>=max_waiting)return std::nullopt; // Past what is not the game's, but not forever.
        }
    }
private:
    static constexpr std::array<std::uint8_t,4> punch_magic{'B','T','2','P'};
    struct Target {sockaddr_in6 at{};bool hard=false;};
    std::runtime_error error(const std::string& what) {return std::runtime_error("Online session: "+what+" (network error "+std::to_string(sockets::lastError())+")");}
    static SOCKET openSocket(std::uint16_t port) {
        const SOCKET s=::socket(AF_INET6,SOCK_DGRAM,IPPROTO_UDP);
        if(s==INVALID_SOCKET)return s;
        int v6_only=0;setsockopt(s,IPPROTO_IPV6,IPV6_V6ONLY,reinterpret_cast<const char*>(&v6_only),sizeof v6_only);
        sockets::ignoreRefusals(s);
        sockaddr_in6 local{};local.sin6_family=AF_INET6;local.sin6_addr=in6addr_any;local.sin6_port=htons(port);
        if(::bind(s,reinterpret_cast<sockaddr*>(&local),sizeof local)) {closesocket(s);return INVALID_SOCKET;}
        return s;
    }
    // An address of either kind as the dual socket uses it (IPv4 as ::ffff:a.b.c.d).
    static bool resolve(const std::string& address,std::uint16_t port,sockaddr_in6& out,int family=AF_UNSPEC) {
        addrinfo hints{};hints.ai_family=family;hints.ai_socktype=SOCK_DGRAM;
        addrinfo* found=nullptr;
        if(getaddrinfo(address.c_str(),std::to_string(port).c_str(),&hints,&found) || !found)return false;
        out={};out.sin6_family=AF_INET6;out.sin6_port=htons(port);
        if(found->ai_family==AF_INET6)std::memcpy(&out,found->ai_addr,sizeof out);
        else {
            const auto* v4=reinterpret_cast<const sockaddr_in*>(found->ai_addr);
            sockets::bytes(out.sin6_addr)[10]=0xFF;sockets::bytes(out.sin6_addr)[11]=0xFF;std::memcpy(&sockets::bytes(out.sin6_addr)[12],&v4->sin_addr,4);
        }
        freeaddrinfo(found);
        return true;
    }
    static bool sameAddress(const LockstepSource& a,const sockaddr_in6& b) {return !std::memcmp(a.address.data(),&b.sin6_addr,sizeof b.sin6_addr);}
    static bool sameAddress(const sockaddr_in6& a,const sockaddr_in6& b) {return !std::memcmp(&a.sin6_addr,&b.sin6_addr,sizeof a.sin6_addr);}
    static bool sameEndpoint(const sockaddr_in6& a,const sockaddr_in6& b) {return a.sin6_port==b.sin6_port && sameAddress(a,b);}
    static bool isV4(const sockaddr_in6& a) {return IN6_IS_ADDR_V4MAPPED(&a.sin6_addr);}
    static std::string text(const sockaddr_in6& a) {
        char out[INET6_ADDRSTRLEN]{};
        if(isV4(a))inet_ntop(AF_INET,&sockets::bytes(a.sin6_addr)[12],out,sizeof out);
        else inet_ntop(AF_INET6,&a.sin6_addr,out,sizeof out);
        return std::string(out)+":"+std::to_string(ntohs(a.sin6_port));
    }
    static std::string text(const LockstepSource& a) {
        sockaddr_in6 at{};at.sin6_port=htons(a.port);std::memcpy(&at.sin6_addr,a.address.data(),a.address.size());
        return text(at);
    }
    // This PC's global IPv6 address (2000::/3), the one it sends from; empty without one. A UDP socket "connected" to an
    // internet address sends nothing; it only picks the address a packet would leave from.
    static std::string globalIpv6() {
        const SOCKET probe=::socket(AF_INET6,SOCK_DGRAM,IPPROTO_UDP);
        if(probe==INVALID_SOCKET)return {};
        std::string out;
        sockaddr_in6 to{};to.sin6_family=AF_INET6;to.sin6_port=htons(53);inet_pton(AF_INET6,"2001:4860:4860::8888",&to.sin6_addr);
        sockaddr_in6 local{};sockets::Length size=sizeof local;
        if(!::connect(probe,reinterpret_cast<sockaddr*>(&to),sizeof to) && !getsockname(probe,reinterpret_cast<sockaddr*>(&local),&size)
           && (sockets::bytes(local.sin6_addr)[0]&0xE0)==0x20) {
            char found[INET6_ADDRSTRLEN]{};
            if(inet_ntop(AF_INET6,&local.sin6_addr,found,sizeof found))out=found;
        }
        closesocket(probe);
        return out;
    }
    static void sendFrom(SOCKET s,const sockaddr_in6& to,std::span<const std::uint8_t> packet) {
        ::sendto(s,reinterpret_cast<const char*>(packet.data()),int(packet.size()),0,reinterpret_cast<const sockaddr*>(&to),sizeof to);
    }
    bool stunAsking() const {return !stun_servers_.empty() && !stun_settled_;}
    bool hard() const {return v4_ && v4_->changes_port;}
    // Starts reaching the other side's addresses with `payload` (the joiner's greeting, or the host's punch packet).
    void startReaching(const std::vector<Target>& targets,std::vector<std::uint8_t> payload) {
        reach_=targets;payload_=std::move(payload);last_reach_={};
        const bool easy_v4=std::any_of(reach_.begin(),reach_.end(),[](const Target& t){return isV4(t.at) && !t.hard;});
        const bool hard_v4=std::any_of(reach_.begin(),reach_.end(),[](const Target& t){return isV4(t.at) && t.hard;});
        if(hard() && easy_v4) {
            while(extras_.size()<hard_ports) {const SOCKET s=openSocket(0);if(s==INVALID_SOCKET)break;extras_.push_back(s);}
        }
        std::cerr<<"Online session: reaching";
        for(const auto& t:reach_)std::cerr<<' '<<text(t.at)<<(t.hard?" (its router changes ports: probing its ports)":"");
        if(!extras_.empty())std::cerr<<"; this router changes ports: "<<extras_.size()<<" ports opened toward it";
        if(hard() && hard_v4)std::cerr<<"; both routers change ports, which rarely meet";
        std::cerr<<std::endl;
    }
    void closeExtras(SOCKET keep) {
        for(const SOCKET s:extras_)if(s!=keep)closesocket(s);
        extras_.clear();
        if(keep!=INVALID_SOCKET && keep!=main_)extras_.push_back(keep);
    }
    // A datagram on socket `s`: STUN answers and punch packets are handled here, a packet of this game is returned.
    std::optional<LockstepPacket> take(SOCKET s) {
        std::array<std::uint8_t,1500> bytes;
        sockaddr_in6 from{};sockets::Length from_size=sizeof from;
        const int size=::recvfrom(s,reinterpret_cast<char*>(bytes.data()),int(bytes.size()),0,reinterpret_cast<sockaddr*>(&from),&from_size);
        if(size<0)return std::nullopt;
        const std::span packet(bytes.data(),std::size_t(size));
        if(stun::isStun(packet)) {if(s==main_)stunAnswer(packet,from);return std::nullopt;}
        if(packet.size()<5 || !std::equal(magic.begin(),magic.end(),packet.begin()))return std::nullopt; // Also a punch packet: it only opens the way.
        // The joiner hears the host at any of its addresses (any port: a router that changes ports answers from another)
        // until the session's number tells who it is.
        if(!host_ && !has_peer_ && !std::any_of(targets_.begin(),targets_.end(),[&](const Target& t){return sameAddress(from,t.at);}))return std::nullopt;
        LockstepPacket out{{packet.begin(),packet.end()},{}};
        std::memcpy(out.from.address.data(),&from.sin6_addr,out.from.address.size());
        out.from.scope=from.sin6_scope_id;out.from.port=ntohs(from.sin6_port);out.from.socket=std::uintptr_t(s);
        return out;
    }
    // A STUN server's answer: the port it saw. Once both answered (or 2 s after the first), the IPv4 address is settled,
    // marked when the two saw different ports (the router changes ports).
    void stunAnswer(std::span<const std::uint8_t> packet,const sockaddr_in6& from) {
        const auto m=stun::mapped(packet,transaction_);
        if(!m || stun_settled_)return;
        for(std::size_t n=0;n<stun_servers_.size();++n)
            if(sameEndpoint(from,stun_servers_[n]))stun_ports_[n]=m->port;
        in_addr ip{};ip.s_addr=htonl(m->ip);
        char found[INET_ADDRSTRLEN]{};
        if(inet_ntop(AF_INET,&ip,found,sizeof found))stun_ip_=found;
        if(!first_answer_)first_answer_=Clock::now();
        if(std::all_of(stun_ports_.begin(),stun_ports_.end(),[](unsigned p){return p!=0;}))settle();
    }
    void settle() {
        stun_settled_=true;
        std::vector<unsigned> seen;for(const unsigned p:stun_ports_)if(p)seen.push_back(p);
        if(seen.empty() || stun_ip_.empty()) {std::cerr<<"Online session: STUN: no answer"<<(ipv6_.empty()?"; no IPv6":"; IPv6 only")<<std::endl;return;}
        const bool changes=seen.size()==2 && seen[0]!=seen[1];
        v4_=connection_code::Address{stun_ip_,std::uint16_t(seen.back()),changes};
        std::cerr<<"Online session: STUN: ports seen";
        for(const unsigned p:stun_ports_)std::cerr<<' '<<p;
        std::cerr<<" (local "<<port_<<"): "<<(changes?"the router gives each destination a new port":"the router keeps the port")
                 <<(ipv6_.empty()?"; no IPv6":"; IPv6 too")<<std::endl;
    }
    // Every 100 ms until the other side is heard: the exact addresses get the payload; a hard side's address gets it at
    // `probes_per_tick` random ports; from a hard side each opened port sends it to the easy side once a second.
    void tend() {
        const auto now=Clock::now();
        if(stunAsking()) {
            if((first_answer_ && now-*first_answer_>=std::chrono::seconds(2)) || now-made_>=std::chrono::seconds(10))settle();
            else if(now-last_stun_>=std::chrono::milliseconds(500)) {
                const auto request=stun::request(transaction_);
                for(std::size_t n=0;n<stun_servers_.size();++n)if(!stun_ports_[n])sendFrom(main_,stun_servers_[n],request);
                last_stun_=now;
            }
        }
        if(has_peer_ || reach_.empty() || now-last_reach_<std::chrono::milliseconds(100))return;
        last_reach_=now;
        std::uniform_int_distribution<int> port(1024,65535);
        for(const auto& t:reach_) {
            if(!t.hard || !isV4(t.at)) {sendFrom(main_,t.at,payload_);continue;}
            for(unsigned n=0;n<probes_per_tick;++n) {auto at=t.at;at.sin6_port=htons(std::uint16_t(port(random_)));sendFrom(main_,at,payload_);++probes_;}
        }
        if(!extras_.empty()) {
            const std::size_t share=(extras_.size()+9)/10;
            for(std::size_t n=0;n<share;++n,++extra_turn_) {
                const SOCKET s=extras_[extra_turn_%extras_.size()];
                for(const auto& t:reach_)if(isV4(t.at) && !t.hard)sendFrom(s,t.at,payload_);
            }
        }
    }
    bool host_,started_=false,has_peer_=false;
    Clock::time_point made_;
    SOCKET main_=INVALID_SOCKET;std::uint16_t port_=0;
    std::vector<SOCKET> extras_;std::size_t extra_turn_=0; // A hard side's opened ports.
    LockstepSource peer_{};
    std::vector<Target> expected_; // The host's: the addresses of the joiner's reply code.
    std::vector<Target> targets_; // The joiner's: the host's addresses.
    std::vector<Target> reach_;std::vector<std::uint8_t> payload_;Clock::time_point last_reach_{};std::uint64_t probes_=0;
    std::vector<sockaddr_in6> stun_servers_;std::vector<unsigned> stun_ports_;stun::Transaction transaction_{};
    Clock::time_point last_stun_{};std::optional<Clock::time_point> first_answer_;bool stun_settled_=false;std::string stun_ip_;
    std::optional<connection_code::Address> v4_;std::string ipv6_;
    std::mt19937 random_{7};
};
}

std::unique_ptr<LockstepTransport> hostUdp(std::uint16_t port,bool stun,bool hard) {return std::make_unique<UdpTransport>(true,std::vector<connection_code::Address>{},port,stun,hard);}
std::unique_ptr<LockstepTransport> joinUdp(const std::vector<connection_code::Address>& host,bool stun,bool hard) {return std::make_unique<UdpTransport>(false,host,0,stun,hard);}
