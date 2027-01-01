#!/bin/bash
# Проганяє всі тести Origin++ (паралельно): перекласти, зібрати, запустити, порівняти вивід.
#   tests/run_tests.sh [компілятор]        за замовчуванням ./origin
cd "$(dirname "$0")/.." || exit 1
ORIGIN=${1:-./origin}
[ -x "$ORIGIN" ] || { echo "Немає компілятора $ORIGIN. Спершу запусти ./bootstrap.sh"; exit 1; }
export ORIGIN CXX=${CXX:-c++} TMP_DIR=$(mktemp -d) ROOT=$PWD
trap 'rm -rf "$TMP_DIR"' EXIT

jeden() {
    name=$(basename "$1" .ori); dir=$TMP_DIR/$name; mkdir -p "$dir"
    in=/dev/null; [ -f "tests/$name.in" ] && in=$ROOT/tests/$name.in
    if ! "$ORIGIN" "$1" "$dir/out.cpp" > "$dir/log" 2>&1; then
        echo "FAIL $name: не перекладено: $(head -3 "$dir/log")"
    elif ! "$CXX" -std=c++17 -I"$ROOT" "$dir/out.cpp" -o "$dir/bin" > "$dir/log" 2>&1; then
        echo "FAIL $name: C++ не зібрано: $(grep -m3 error: "$dir/log")"
    elif ! (cd "$dir" && ./bin a "b c" < "$in" > out.txt 2>&1); then
        echo "FAIL $name: програма впала"
    elif ! diff "tests/$name.out" "$dir/out.txt" > "$dir/log"; then
        echo "FAIL $name: інший вивід (< очікувалось, > вийшло)"; head -20 "$dir/log"
    else
        echo "ok   $name"
    fi
}
# tests/errors: програма з помилкою, перший рядок файлу — коментар з очікуваним повідомленням
chybny() {
    name=errors/$(basename "$1" .ori)
    want=$(head -1 "$1" | sed 's/^# *//')
    got=$("$ORIGIN" "$1" "$TMP_DIR/$(basename "$1").cpp" 2>&1); code=$?
    if [ $code -eq 0 ]; then echo "FAIL $name: помилку не помічено"
    elif [[ "$got" != *"$want"* ]]; then echo "FAIL $name: очікувалось '$want', вийшло '$got'"
    else echo "ok   $name"; fi
}
export -f jeden chybny
{
    printf '%s\0' tests/*.ori | xargs -0 -P 8 -I{} bash -c 'jeden "{}"'
    printf '%s\0' tests/errors/*.ori | xargs -0 -P 8 -I{} bash -c 'chybny "{}"'
} > "$TMP_DIR/result"
sort "$TMP_DIR/result" | grep -v '^ok' 
passed=$(grep -c '^ok' "$TMP_DIR/result"); failed=$(grep -c '^FAIL' "$TMP_DIR/result")
echo "Пройшло: $passed, впало: $failed"
[ "$failed" -eq 0 ]
