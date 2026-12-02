#pragma once

#include <string>
#include <string_view>

namespace BWMenuAddress
{
inline bool ReadNumber(std::string_view Text, unsigned Limit, unsigned& Number)
{
    if (Text.empty() || Text.size() > 5) return false;
    Number = 0;
    for (const char C : Text)
    {
        if (C < '0' || C > '9') return false;
        Number = Number * 10 + static_cast<unsigned>(C - '0');
    }
    return Number <= Limit;
}

inline bool IsIPv4(std::string_view Host)
{
    for (unsigned I = 0; I < 4; ++I)
    {
        const size_t Dot = Host.find('.');
        if ((Dot == std::string_view::npos) != (I == 3)) return false;
        const auto Part = Host.substr(0, Dot);
        unsigned Octet;
        if (Part.size() > 3 || (Part.size() > 1 && Part.front() == '0') || !ReadNumber(Part, 255, Octet)) return false;
        if (Dot != std::string_view::npos) Host.remove_prefix(Dot + 1);
    }
    return true;
}

inline bool IsHostName(std::string_view Host)
{
    if (Host.empty() || Host.size() > 253) return false;
    bool AllNumeric = true;
    while (true)
    {
        const size_t Dot = Host.find('.');
        const auto Label = Host.substr(0, Dot);
        if (Label.empty() || Label.size() > 63 || Label.front() == '-' || Label.back() == '-') return false;
        bool HasLetter = false;
        for (const char C : Label)
        {
            const bool Letter = C >= 'a' && C <= 'z';
            HasLetter |= Letter;
            if (!Letter && !(C >= '0' && C <= '9') && C != '-') return false;
        }
        // Legacy numeric IPv4 forms are interpreted differently between resolvers.
        const bool HexOctet = Label.size() > 2 && Label.rfind("0x", 0) == 0 &&
            Label.find_first_not_of("0123456789abcdef", 2) == std::string_view::npos;
        AllNumeric &= (Label.find_first_not_of("0123456789") == std::string_view::npos || HexOctet);
        if (Dot == std::string_view::npos) return HasLetter && !AllNumeric;
        Host.remove_prefix(Dot + 1);
    }
}

inline bool TryParse(std::string_view Input, std::string& Out)
{
    const size_t First = Input.find_first_not_of(" \t\r\n");
    if (First == std::string_view::npos) return false;
    const size_t Last = Input.find_last_not_of(" \t\r\n");
    if (Last - First + 1 > 260) return false;
    std::string Lower(Input.substr(First, Last - First + 1));
    for (char& C : Lower) if (C >= 'A' && C <= 'Z') C += 'a' - 'A';
    const std::string_view Address(Lower);
    const size_t Colon = Address.find(':');
    auto Host = Address.substr(0, Colon);
    if (!Host.empty() && Host.back() == '.') Host.remove_suffix(1);
    unsigned Port = 7777;
    if (Colon != std::string_view::npos && (!ReadNumber(Address.substr(Colon + 1), 65535, Port) || Port == 0)) return false;
    if (!IsIPv4(Host) && !IsHostName(Host)) return false;
    Out = std::string(Host) + ":" + std::to_string(Port);
    return true;
}
}
