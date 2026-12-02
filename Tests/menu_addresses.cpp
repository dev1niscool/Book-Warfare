#include "BWMenuAddress.h"

#include <iostream>
#include <utility>
#include <vector>

int main()
{
    const std::vector<std::pair<std::string, std::string>> Valid{
        {"127.0.0.1", "127.0.0.1:7777"},
        {"  10.4.20.40:60001  ", "10.4.20.40:60001"},
        {"192.168.0.1", "192.168.0.1:7777"},
        {"172.31.255.255:65535", "172.31.255.255:65535"},
        {"169.254.0.1", "169.254.0.1:7777"},
        {"100.64.1.1", "100.64.1.1:7777"},
        {"192.0.2.30:1", "192.0.2.30:1"},
        {"203.0.113.42", "203.0.113.42:7777"},
        {"198.51.100.40:9001", "198.51.100.40:9001"},
        {"MY-pc.local:07777", "my-pc.local:7777"},
        {"PC01", "pc01:7777"},
        {"pc01.home.arpa", "pc01.home.arpa:7777"},
        {"localhost", "localhost:7777"},
        {"books.example.org:11111", "books.example.org:11111"},
        {"Books.Example.ORG.", "books.example.org:7777"},
        {"100.example.org", "100.example.org:7777"},
        {"xn--bcher-kva.example", "xn--bcher-kva.example:7777"}
    };
    const std::vector<std::string> Invalid{
        "", "  \t", ".local", "0x08080808", "0x7f.0x00.0x00.0x01", "127.1", "192.168.0.256",
        "192.168.01.1", "192.168.1.", "1.1.1.1:0", "pc:65536", "pc:", "pc:80/mypath",
        "file:///c:/notes", "pc:7777?listen", "user@library", "localhost:-1", "1234567",
        "a..c.local", "-room", "room-", "pc:1:2", "[::1]", std::string(64, 'a'),
        "pc/%2F?listen", "192.168.11xx.0", "library:00000", std::string("library\0other", 13),
        "https://books.example.org:7777", "books.example.org;quit", "books.example.org/Engine/Maps/Entry",
        "books..example", "a.b..", "books.example.org\r\nsecond-host", "2001:db8::1", "7777"
    };
    std::string Out;
    for (const auto& Pair : Valid)
    {
        if (!BWMenuAddress::TryParse(Pair.first, Out) || Out != Pair.second)
        {
            std::cerr << "Invalid normalization for " << Pair.first << '\n';
            return 1;
        }
    }
    for (const auto& Input : Invalid)
    {
        if (BWMenuAddress::TryParse(Input, Out))
        {
            std::cerr << "Unexpectedly accepted " << Input << '\n';
            return 1;
        }
    }
    std::cout << Valid.size() + Invalid.size() << " direct-address checks passed\n";
}
