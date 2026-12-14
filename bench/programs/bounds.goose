fn main() {
    let n = 5000000;
    var buf: i64[1024] = [0; 1024];
    var i = 0;
    while i < 1024 { buf[i] = i; i++; }
    i = 0;
    var acc = 0;
    while i < n {
        let idx = i % 1024;
        buf[idx] = buf[idx] + 1;
        acc += buf[idx];
        i++;
    }
    print(acc);
}
