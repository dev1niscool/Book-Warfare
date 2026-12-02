#include "BWMenuAddress.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBWMenuAddressTest, "BookWarfare.Menu.DirectAddresses",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext |
    EAutomationTestFlags::ServerContext | EAutomationTestFlags::CommandletContext |
    EAutomationTestFlags::ProgramContext | EAutomationTestFlags::EngineFilter)

bool FBWMenuAddressTest::RunTest(const FString& Parameters)
{
    std::string Endpoint;
    TestTrue(TEXT("Local PC names with optional ports"), BWMenuAddress::TryParse(" Study-PC.local:8000 ", Endpoint));
    TestTrue(TEXT("Normalizes casing and spacing"), Endpoint == "study-pc.local:8000");
    TestTrue(TEXT("Private dotted decimal host"), BWMenuAddress::TryParse("192.168.4.5", Endpoint));
    TestTrue(TEXT("Includes packaged default port"), Endpoint == "192.168.4.5:7777");
    TestTrue(TEXT("Public IPv4"), BWMenuAddress::TryParse("203.0.113.42:7777", Endpoint));
    TestTrue(TEXT("DNS endpoint"), BWMenuAddress::TryParse("books.example.org:9000", Endpoint));
    for (const char* Input : {"", "https://example.com", "8.8.8.256", "0x08080808", "pc:65536", "pc:0",
                              "192.168.1.256", "127.0.0.1?listen", "localhost:7777/Engine/Maps/Entry"})
    {
        TestFalse(FString::Printf(TEXT("Reject '%s'"), UTF8_TO_TCHAR(Input)), BWMenuAddress::TryParse(Input, Endpoint));
    }
    return true;
}
#endif
