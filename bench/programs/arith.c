#include <stdio.h>
#include <stdint.h>
int main(void) {
    int64_t n = 5000000, i = 0, x = 1, acc = 0;
    while (i < n) {
        x = (x * 1103515245 + 12345) % 2147483647;
        acc += x % 1000;
        i++;
    }
    printf("%lld\n", (long long)acc);
    return 0;
}
