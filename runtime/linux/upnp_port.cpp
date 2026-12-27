// UpnpPort (host/upnp_port.h) on Linux, which has no UPnP of its own: the router is looked for by SSDP (a question to a
// multicast address), describes itself in XML, and takes the request as SOAP over HTTP (UPnP Forum, WANIPConnection:1).
#include "host/upnp_port.h"
#include "host/sockets.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace {
using Clock=std::chrono::steady_clock;
constexpr std::size_t largest_answer=1<<20;

struct Url {std::string host,port,path;};
std::optional<Url> parsed(const std::string& text) {
    if(!text.starts_with("http://"))return std::nullopt;
    const auto slash=text.find('/',7);
    const auto place=text.substr(7,slash==std::string::npos?slash:slash-7);
    const auto colon=place.find(':');
    Url url{place.substr(0,colon),colon==std::string::npos?"80":place.substr(colon+1),slash==std::string::npos?"/":text.substr(slash)};
    if(url.host.empty() || url.port.empty() || url.port.find_first_not_of("0123456789")!=std::string::npos)return std::nullopt;
    return url;
}
std::string lower(std::string text) {for(auto& c:text)c=char(std::tolower(static_cast<unsigned char>(c)));return text;}
std::string trimmed(const std::string& text) {
    const auto from=text.find_first_not_of(" \t\r\n"),to=text.find_last_not_of(" \t\r\n");
    return from==std::string::npos?std::string():text.substr(from,to-from+1);
}
// The text of the first element of this name from `at` on (a router may put a namespace before the name).
std::string element(std::string_view xml,const std::string& name,std::size_t at=0) {
    for(;(at=xml.find('<',at))!=std::string_view::npos;++at) {
        const auto end=xml.find_first_of(" >/",at+1);
        if(end==std::string_view::npos)return {};
        auto tag=xml.substr(at+1,end-at-1);
        if(const auto colon=tag.find(':');colon!=std::string_view::npos)tag.remove_prefix(colon+1);
        if(tag!=name)continue;
        const auto from=xml.find('>',at);
        if(from==std::string_view::npos)return {};
        const auto to=xml.find('<',from);
        return trimmed(std::string(xml.substr(from+1,to==std::string_view::npos?to:to-from-1)));
    }
    return {};
}
std::string header(const std::string& answer,const std::string& name) {
    for(std::size_t at=0;at<answer.size();) {
        const auto end=std::min(answer.find("\r\n",at),answer.size());const auto line=answer.substr(at,end-at);at=end+2;
        if(const auto colon=line.find(':');colon!=std::string::npos && lower(line.substr(0,colon))==name)return trimmed(line.substr(colon+1));
    }
    return {};
}

struct Answer {unsigned code=0;std::string body;};
// One HTTP request; code 0 when nothing came within three seconds.
Answer http(const Url& url,const std::string& method,const std::string& headers,const std::string& body) {
    Answer answer;
    addrinfo hints{},*found=nullptr;hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;hints.ai_flags=AI_NUMERICHOST|AI_NUMERICSERV;
    if(getaddrinfo(url.host.c_str(),url.port.c_str(),&hints,&found) || !found)return answer;
    const SOCKET s=::socket(AF_INET,SOCK_STREAM|SOCK_CLOEXEC,0);
    timeval patience{3,0};
    setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&patience,sizeof patience);setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,&patience,sizeof patience);
    const std::string request=method+" "+url.path+" HTTP/1.1\r\nHost: "+url.host+":"+url.port+"\r\nConnection: close\r\n"+headers
        +"Content-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
    std::string text;
    if(s!=INVALID_SOCKET && !::connect(s,found->ai_addr,found->ai_addrlen) && ::send(s,request.data(),request.size(),MSG_NOSIGNAL)==ssize_t(request.size())) {
        const auto until=Clock::now()+std::chrono::seconds(3);
        char part[4096];
        while(text.size()<largest_answer && Clock::now()<until) {
            const auto got=::recv(s,part,sizeof part,0);
            if(got<=0)break;
            text.append(part,std::size_t(got));
            // Some routers keep the connection open: the length they told is enough.
            if(const auto end=text.find("\r\n\r\n");end!=std::string::npos)
                if(const auto length=header(text.substr(0,end),"content-length");!length.empty() && length.size()<8
                   && length.find_first_not_of("0123456789")==std::string::npos && text.size()>=end+4+std::stoul(length))break;
        }
    }
    if(s!=INVALID_SOCKET)closesocket(s);
    freeaddrinfo(found);
    const auto end=text.find("\r\n\r\n");
    if(end==std::string::npos || !text.starts_with("HTTP/1.") || text.size()<12)return answer;
    answer.code=unsigned(std::strtoul(text.c_str()+9,nullptr,10));answer.body=text.substr(end+4);
    return answer;
}

struct Router {Url control;std::string service;};
// The service in the router's description that forwards ports.
std::optional<Router> describedAt(const std::string& location,const std::string& from) {
    const auto url=parsed(location);
    if(!url || url->host!=from)return std::nullopt; // Only the machine that answered is asked further.
    const auto description=http(*url,"GET","","");
    if(description.code!=200)return std::nullopt;
    for(const char* const kind:{"urn:schemas-upnp-org:service:WANIPConnection:2","urn:schemas-upnp-org:service:WANIPConnection:1","urn:schemas-upnp-org:service:WANPPPConnection:1"}) {
        const auto named=description.body.find(kind);
        if(named==std::string::npos)continue;
        auto begin=description.body.rfind("service>",named);
        if(begin==std::string::npos)begin=0;
        const auto end=description.body.find("</",description.body.find("controlURL>",begin));
        const auto control=element(std::string_view(description.body).substr(0,end==std::string::npos?end:end+2),"controlURL",begin?begin-1:0);
        if(control.empty())continue;
        Router router{*url,kind};
        if(const auto whole=parsed(control)) {if(whole->host!=from)continue;router.control=*whole;}
        else router.control.path=control.front()=='/'?control:"/"+control;
        return router;
    }
    return std::nullopt;
}
std::optional<Router> findRouter(const std::string& local,const std::function<bool()>& stopped) {
    const SOCKET s=::socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if(s==INVALID_SOCKET)return std::nullopt;
    sockaddr_in from{};from.sin_family=AF_INET;inet_pton(AF_INET,local.c_str(),&from.sin_addr);
    sockaddr_in all{};all.sin_family=AF_INET;all.sin_port=htons(1900);inet_pton(AF_INET,"239.255.255.250",&all.sin_addr);
    std::optional<Router> router;std::vector<std::string> seen;
    if(!::bind(s,reinterpret_cast<sockaddr*>(&from),sizeof from)) {
        setsockopt(s,IPPROTO_IP,IP_MULTICAST_IF,&from.sin_addr,sizeof from.sin_addr);
        const auto begin=Clock::now();auto asked=begin-std::chrono::hours(1);
        while(!router && !stopped() && Clock::now()-begin<std::chrono::seconds(5)) {
            if(Clock::now()-asked>std::chrono::seconds(1)) { // Datagrams get lost: asked again.
                asked=Clock::now();
                for(const char* const kind:{"urn:schemas-upnp-org:device:InternetGatewayDevice:1","urn:schemas-upnp-org:device:InternetGatewayDevice:2"}) {
                    const std::string question=std::string("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\nST: ")+kind+"\r\n\r\n";
                    ::sendto(s,question.data(),question.size(),0,reinterpret_cast<sockaddr*>(&all),sizeof all);
                }
            }
            pollfd waiting{s,POLLIN,0};
            if(::poll(&waiting,1,100)<=0)continue;
            char text[4096];sockaddr_in who{};socklen_t size=sizeof who;
            const auto got=::recvfrom(s,text,sizeof text,0,reinterpret_cast<sockaddr*>(&who),&size);
            if(got<=0)continue;
            char address[INET_ADDRSTRLEN]{};inet_ntop(AF_INET,&who.sin_addr,address,sizeof address);
            const auto location=header(std::string(text,std::size_t(got)),"location");
            if(location.empty() || std::find(seen.begin(),seen.end(),location)!=seen.end())continue;
            seen.push_back(location);
            router=describedAt(location,address);
        }
    }
    closesocket(s);
    return router;
}
Answer ask(const Router& router,const std::string& action,const std::string& arguments) {
    return http(router.control,"POST","Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPAction: \""+router.service+"#"+action+"\"\r\n",
        "<?xml version=\"1.0\"?>\r\n<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\">"
        "<s:Body><u:"+action+" xmlns:u=\""+router.service+"\">"+arguments+"</u:"+action+"></s:Body></s:Envelope>\r\n");
}
}

UpnpPort::UpnpPort(std::uint16_t port):port_(port),thread_([this]{run();}) {}

UpnpPort::~UpnpPort() {close();thread_.join();}
void UpnpPort::close() {
    {std::lock_guard guard(lock_);stop_=true;}
    stop_signal_.notify_all();
}
void UpnpPort::closeAll(std::chrono::milliseconds patience) {
    all_close_=true;
    for(const auto until=std::chrono::steady_clock::now()+patience;open_ && std::chrono::steady_clock::now()<until;)
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
}
bool UpnpPort::waitForEnd(std::chrono::seconds limit) {
    const auto until=std::chrono::steady_clock::now()+limit;
    std::unique_lock guard(lock_);
    while(!stop_ && !all_close_ && std::chrono::steady_clock::now()<until)stop_signal_.wait_for(guard,std::chrono::milliseconds(200)); // closeAll does not signal.
    return stop_ || all_close_;
}

UpnpPort::State UpnpPort::state() const {std::lock_guard guard(lock_);return state_;}
std::string UpnpPort::externalAddress() const {std::lock_guard guard(lock_);return external_;}
std::string UpnpPort::failure() const {std::lock_guard guard(lock_);return failure_;}

std::string UpnpPort::localAddress() {
    // "Connecting" a UDP socket sends nothing; it only picks the address a packet would leave from.
    const SOCKET s=::socket(AF_INET,SOCK_DGRAM|SOCK_CLOEXEC,0);
    if(s==INVALID_SOCKET)return {};
    std::string address;
    sockaddr_in to{},local{};to.sin_family=AF_INET;to.sin_port=htons(53);inet_pton(AF_INET,"8.8.8.8",&to.sin_addr);
    socklen_t size=sizeof local;
    if(!::connect(s,reinterpret_cast<sockaddr*>(&to),sizeof to) && !getsockname(s,reinterpret_cast<sockaddr*>(&local),&size) && local.sin_addr.s_addr) {
        char text[INET_ADDRSTRLEN]{};
        if(inet_ntop(AF_INET,&local.sin_addr,text,sizeof text))address=text;
    }
    closesocket(s);
    return address;
}

void UpnpPort::run() {
    const auto fail=[&](const std::string& why) {std::lock_guard guard(lock_);state_=State::Failed;failure_=why;};
    const auto stopped=[this] {std::lock_guard guard(lock_);return stop_;};
    const std::string port=std::to_string(port_),named="<NewRemoteHost></NewRemoteHost><NewExternalPort>"+port+"</NewExternalPort><NewProtocol>UDP</NewProtocol>";
    std::optional<Router> router;
    ++open_;
    const std::string local=localAddress();
    // Asked for an hour and again every half: the port of a program that was ended closes by itself. Some routers only know
    // ports without an end (error 725).
    unsigned seconds=3600;
    const auto open=[&] {
        const auto request=[&]{return ask(*router,"AddPortMapping",named+"<NewInternalPort>"+port+"</NewInternalPort><NewInternalClient>"+local
            +"</NewInternalClient><NewEnabled>1</NewEnabled><NewPortMappingDescription>Lost Courage online battle</NewPortMappingDescription><NewLeaseDuration>"+std::to_string(seconds)+"</NewLeaseDuration>");};
        auto answer=request();
        if(answer.code!=200 && seconds && element(answer.body,"errorCode")=="725") {seconds=0;answer=request();}
        return answer;
    };
    if(local.empty())fail("no network address");
    else if(!(router=findRouter(local,stopped)))fail("no answer from the router");
    else {
        const auto added=open();
        if(added.code!=200) {
            const auto error=element(added.body,"errorCode");
            fail(error=="718"?"the router refused: another PC uses the port":"the router refused"+(error.empty()?"":" (UPnP error "+error+")"));
            router.reset();
        } else {
            auto external=element(ask(*router,"GetExternalIPAddress","").body,"NewExternalIPAddress");
            in_addr checked;if(inet_pton(AF_INET,external.c_str(),&checked)!=1)external.clear();
            std::lock_guard guard(lock_);state_=State::Opened;external_=external;
        }
    }
    if(router) {
        while(!waitForEnd(std::chrono::minutes(30)))if(seconds)open();
        ask(*router,"DeletePortMapping",named);
    }
    --open_;
}
