#include <stdio.h>
#include <stdint.h>
int main(void) {
    int64_t n = 5000000, i = 0, idx = 0, acc = 0;
    int64_t buf[1024];
    while (i < 1024) { buf[i] = i; i++; }
    i = 0;
    while (i < n) {
        idx = i % 1024;
        buf[idx] = buf[idx] + 1;
        acc += buf[idx];
        i++;
    }
    printf("%lld\n", (long long)acc);
    return 0;
}
