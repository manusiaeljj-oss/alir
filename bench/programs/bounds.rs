fn main() {
    let n: i64 = 5_000_000;
    let mut buf = [0i64; 1024];
    let mut i: i64 = 0;
    while i < 1024 { buf[i as usize] = i; i += 1; }
    i = 0;
    let mut acc: i64 = 0;
    while i < n {
        let idx = (i % 1024) as usize;
        buf[idx] += 1;
        acc += buf[idx];
        i += 1;
    }
    println!("{}", acc);
}
