#!/usr/bin/env bash
set -euo pipefail

here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cc="${CC:-gcc}"

"$here/build.sh" >/dev/null

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

failures=0
count=0

check_case() {
    name="$1"
    expected_exit="$2"
    expected_out="$3"
    expected_err="$4"
    src="$tmp/$name.flow"
    cat > "$src"
    for compiler in alir-compiler stage0; do
        count=$((count + 1))
        if [ "$compiler" = stage0 ]; then
            "$here/stage0" "$src" "$tmp/$name.$compiler.c" \
                2>"$tmp/$name.$compiler.cerr" || {
                echo "FAIL $name/$compiler: compile"
                failures=$((failures + 1))
                continue
            }
        else
            "$here/alir-compiler" "$src" >"$tmp/$name.$compiler.c" \
                2>"$tmp/$name.$compiler.cerr" || {
                echo "FAIL $name/$compiler: compile"
                failures=$((failures + 1))
                continue
            }
        fi
        if ! "$cc" -std=c11 -O2 -Wall -Wextra -Werror \
            "$tmp/$name.$compiler.c" -o "$tmp/$name.$compiler" \
            2>"$tmp/$name.$compiler.gcc"; then
            echo "FAIL $name/$compiler: gcc rejected output"
            cat "$tmp/$name.$compiler.gcc"
            failures=$((failures + 1))
            continue
        fi
        set +e
        "$tmp/$name.$compiler" >"$tmp/$name.$compiler.out" \
            2>"$tmp/$name.$compiler.err"
        actual_exit=$?
        set -e
        actual_out="$(cat "$tmp/$name.$compiler.out")"
        actual_err="$(cat "$tmp/$name.$compiler.err")"
        if [ "$actual_exit" != "$expected_exit" ] ||
           [ "$actual_out" != "$expected_out" ] ||
           [ "$actual_err" != "$expected_err" ]; then
            echo "FAIL $name/$compiler: exit=$actual_exit out=[$actual_out] err=[$actual_err]"
            echo "     expected exit=$expected_exit out=[$expected_out] err=[$expected_err]"
            failures=$((failures + 1))
        else
            echo "PASS $name/$compiler"
        fi
    done
}

check_case add-overflow 1 "" "alir: integer overflow (baris 1)" <<'EOF'
cetak(9223372036854775807 + 1);
EOF

check_case valid-min 0 "-9223372036854775808" "" <<'EOF'
cetak(-9223372036854775808);
EOF

check_case sub-overflow 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(m - 1);
EOF

check_case mul-overflow 1 "" "alir: integer overflow (baris 1)" <<'EOF'
cetak(9223372036854775807 * 2);
EOF

check_case div-zero 1 "" "alir: division by zero (baris 1)" <<'EOF'
cetak(1 / 0);
EOF

check_case mod-zero 1 "" "alir: modulo by zero (baris 1)" <<'EOF'
cetak(1 % 0);
EOF

check_case min-div-neg1 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(m / (0 - 1));
EOF

check_case min-mod-neg1 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(m % (0 - 1));
EOF

check_case neg-min 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(0 - m);
EOF

check_case valid-add 0 "5" "" <<'EOF'
cetak(2 + 3);
EOF

check_case valid-sub 0 "-5" "" <<'EOF'
cetak(3 - 8);
EOF

check_case valid-mul 0 "42" "" <<'EOF'
cetak(6 * 7);
EOF

check_case valid-div 0 $'3\n-3' "" <<'EOF'
cetak(7 / 2);
cetak((0 - 7) / 2);
EOF

check_case valid-mod 0 $'1\n-1' "" <<'EOF'
cetak(7 % 3);
cetak((0 - 7) % 3);
EOF

check_case min-div-one 0 "-9223372036854775808" "" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(m / 1);
EOF

check_case min-mod-one 0 "0" "" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(m % 1);
EOF

check_case unary-neg 0 "-5" "" <<'EOF'
state x: int = 5;
cetak(-x);
EOF

check_case unary-neg-min 1 "" "alir: integer overflow (baris 2)" <<'EOF'
state m: int = 0 - 9223372036854775807 - 1;
cetak(-m);
EOF

positive_min="$tmp/positive-min.flow"
cat > "$positive_min" <<'EOF'
cetak(9223372036854775808);
EOF
for compiler in alir-compiler stage0; do
    count=$((count + 1))
    if [ "$compiler" = stage0 ]; then
        "$here/stage0" "$positive_min" "$tmp/positive-min.stage0.c" \
            2>"$tmp/positive-min.stage0.err" && {
            echo "FAIL positive-min-rejected/$compiler: compiler accepted out-of-range literal"
            failures=$((failures + 1))
            continue
        }
        echo "PASS positive-min-rejected/$compiler"
    else
        "$here/alir-compiler" "$positive_min" >"$tmp/positive-min.alir-compiler.c" \
            2>"$tmp/positive-min.alir-compiler.err" && {
            echo "FAIL positive-min-rejected/$compiler: compiler accepted out-of-range literal"
            failures=$((failures + 1))
            continue
        }
        echo "PASS positive-min-rejected/$compiler"
    fi
done

# P2 regression: operands that call functions must evaluate left-to-right in
# checked and --fast modes, at every GCC/Clang optimization level.
eval_src="$tmp/eval-order.flow"
cat > "$eval_src" <<'EOF'
state x: int = 0;
fungsi f() -> int {
    x = x - 100;
    kembali x;
}
fungsi g() -> int {
    x = x + 10;
    kembali x;
}
cetak(f() + g());
EOF
for compiler in alir-compiler stage0; do
    for mode in default fast; do
        count=$((count + 1))
        if [ "$compiler" = stage0 ]; then
            if [ "$mode" = fast ]; then
                "$here/stage0" --fast "$eval_src" "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            else
                "$here/stage0" "$eval_src" "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            fi
        else
            if [ "$mode" = fast ]; then
                "$here/alir-compiler" --fast "$eval_src" \
                    > "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            else
                "$here/alir-compiler" "$eval_src" \
                    > "$tmp/eval.$compiler.$mode.c" \
                    2>"$tmp/eval.$compiler.$mode.cerr" || {
                    echo "FAIL eval-order/$compiler/$mode: compile"
                    failures=$((failures + 1))
                    continue
                }
            fi
        fi
        mode_ok=1
        for opt in -O0 -O1 -O2 -O3; do
            if ! "$cc" -std=c11 "$opt" -Wall -Wextra -Werror \
                "$tmp/eval.$compiler.$mode.c" \
                -o "$tmp/eval.$compiler.$mode" \
                2>"$tmp/eval.$compiler.$mode.gcc"; then
                echo "FAIL eval-order/$compiler/$mode/$opt: compiler rejected output"
                cat "$tmp/eval.$compiler.$mode.gcc"
                failures=$((failures + 1))
                mode_ok=0
                break
            fi
            actual="$("$tmp/eval.$compiler.$mode")"
            if [ "$actual" != "-190" ]; then
                echo "FAIL eval-order/$compiler/$mode/$opt: got [$actual] want [-190]"
                failures=$((failures + 1))
                mode_ok=0
                break
            fi
        done
        if [ "$mode_ok" -eq 1 ]; then
            echo "PASS eval-order/$compiler/$mode (-O0..-O3)"
        fi
    done
done

if [ "$failures" -ne 0 ]; then
    echo "$failures of $count arithmetic runs failed"
    exit 1
fi
echo "all $count arithmetic runs passed"
