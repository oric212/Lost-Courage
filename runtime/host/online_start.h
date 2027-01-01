// What the menu's "Online battle" (online_menu.h) gives the battle's start, without a window.
#pragma once
#include "host/connection_code.h"
#include "host/settings.h"
#include <cctype>
#include <stdexcept>
#include <string>

namespace online_menu {
// What was typed or pasted as the host's: a code (connection_code.h), or an address, which has a dot. A mistyped code is
// neither, and is refused here, not after a restart.
inline bool usable(const std::string& text) {return !connection_code::readAll(text).empty() || (text.find('.')!=std::string::npos && text.front()!='.' && text.back()!='.');}
// BT2_NET for the settings; `how`: "host" or "join".
inline std::string net(const Settings& s,const std::string& how) {
    const auto port=std::to_string(s.online_port);
    if(how=="host")return "host:"+port;
    if(how!="join")throw std::runtime_error("BT2_ONLINE is host or join: "+how);
    return "join:"+s.online_address+(connection_code::readAll(s.online_address).empty()?":"+port:"");
}
inline std::string shown(const std::string& code) {
    std::string out=code.size()>14?code.substr(0,9)+"...":code;
    if(code.find('.')==std::string::npos)for(auto& c:out)c=char(std::toupper(static_cast<unsigned char>(c)));
    return out;
}
}
