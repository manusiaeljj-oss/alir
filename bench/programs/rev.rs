fn main() {
    let n: i64 = 20_000;
    let mut buf = [0i64; 1000];
    let mut i: i64 = 0;
    let mut acc: i64 = 0;
    while i < 1000 { buf[i as usize] = i; i += 1; }
    let mut r: i64 = 0;
    while r < n {
        i = 999;
        while i >= 0 { acc += buf[i as usize]; i -= 1; }
        r += 1;
    }
    println!("{}", acc);
}
