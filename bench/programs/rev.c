#include <stdio.h>
#include <stdint.h>
int main(void) {
    int64_t n = 20000, i = 0, r = 0, acc = 0;
    int64_t buf[1000];
    while (i < 1000) { buf[i] = i; i++; }
    while (r < n) {
        i = 999;
        while (i >= 0) { acc += buf[i]; i--; }
        r++;
    }
    printf("%lld\n", (long long)acc);
    return 0;
}
