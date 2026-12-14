fn main() {
    let n = 5000000;
    var i = 0;
    var x = 1;
    var acc = 0;
    while i < n {
        x = (x * 1103515245 + 12345) % 2147483647;
        acc += x % 1000;
        i++;
    }
    print(acc);
}
