fn main() {
    let n: i64 = 5_000_000;
    let mut i: i64 = 0;
    let mut x: i64 = 1;
    let mut acc: i64 = 0;
    while i < n {
        x = (x * 1103515245 + 12345) % 2147483647;
        acc += x % 1000;
        i += 1;
    }
    println!("{}", acc);
}
