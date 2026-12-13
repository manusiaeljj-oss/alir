mod rt {
    #![allow(dead_code)]

    use std::process::exit;

    pub fn die(msg: &str) -> ! {
        eprintln!("{}", msg);
        exit(1)
    }

    pub fn alir_add(a: i64, b: i64) -> i64 {
        a.checked_add(b)
            .unwrap_or_else(|| die("alir: integer overflow"))
    }

    pub fn alir_sub(a: i64, b: i64) -> i64 {
        a.checked_sub(b)
            .unwrap_or_else(|| die("alir: integer overflow"))
    }

    pub fn alir_mul(a: i64, b: i64) -> i64 {
        a.checked_mul(b)
            .unwrap_or_else(|| die("alir: integer overflow"))
    }

    pub fn alir_neg(a: i64) -> i64 {
        a.checked_neg()
            .unwrap_or_else(|| die("alir: integer overflow"))
    }

    pub fn alir_div(a: i64, b: i64) -> i64 {
        if b == 0 {
            die("alir: division by zero");
        }
        if a == i64::MIN && b == -1 {
            die("alir: integer overflow");
        }
        a / b
    }

    pub fn alir_mod(a: i64, b: i64) -> i64 {
        if b == 0 {
            die("alir: modulo by zero");
        }
        if a == i64::MIN && b == -1 {
            die("alir: integer overflow");
        }
        a % b
    }

    pub fn alir_idx(index: i64, size: i64) -> usize {
        if index < 0 || index >= size {
            die("alir: index out of range");
        }
        index as usize
    }

    pub fn alir_byte_teks(text: &str, index: i64) -> i64 {
        let bytes = text.as_bytes();
        if index < 0 || index as u64 >= bytes.len() as u64 {
            die("alir: byte_teks out of range");
        }
        bytes[index as usize] as i64
    }

    pub fn alir_tulis_arr(buffer: &[i64], start: i64, length: i64, capacity: i64) {
        if start < 0 || length < 0 || start > capacity || length > capacity - start {
            die("alir: tulis_arr out of range");
        }
        for k in 0..length {
            print!("{}", (buffer[(start + k) as usize] as u8) as char);
        }
    }
}
