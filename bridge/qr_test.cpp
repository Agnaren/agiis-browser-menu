#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include "src/qr.h"
int main(int n, char** a) { for (int i = 1; i < n; i++) { const Qr q(a[i]); for (const auto& r : q.dark) for (const bool b : r) putchar(b ? '1' : '0'); putchar('\n'); } }
