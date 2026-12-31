// Prints what CarLink would find: address, second router, shared. Contacts the STUN server. Also checks the answer parser.
#include "src/internet.h"
#include <cstdio>
int main() {
    uint8_t ask[20] = {0, 1, 0, 0, 0x21, 0x12, 0xA4, 0x42, 9}, a[32] = {1, 1, 0, 12, 0x21, 0x12, 0xA4, 0x42, 9};
    const uint8_t attribute[] = {0, 0x20, 0, 8, 0, 1, 0, 0, 0x21 ^ 203, 0x12 ^ 0, 0xA4 ^ 113, 0x42 ^ 7};
    memcpy(a + 20, attribute, 12);
    int bad = Internet::parse(a, 32, ask) != 0xCB007107;
    for (int n = 0; n < 32; n++) bad += Internet::parse(a, n, ask) != 0;  // cut short
    a[3] = 200; bad += Internet::parse(a, 32, ask) != 0; a[3] = 12;       // longer than it is
    a[23] = 255; bad += Internet::parse(a, 32, ask) != 0; a[23] = 8;
    a[8] = 1; bad += Internet::parse(a, 32, ask) != 0;                    // not our question
    printf("parser: %d wrong\n", bad);
    WSADATA w; if (WSAStartup(MAKEWORD(2, 2), &w)) return 1;
    static Internet i; i.look("", true);
    do Sleep(100); while (i.get().busy);
    const auto r = i.get();
    printf("address %s, second router %s, shared %d\n", r.address.c_str(), r.secondRouter.c_str(), r.shared);
    return bad;
}
