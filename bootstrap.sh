#!/bin/bash
# Збирає компілятор Origin++ його ж власними силами. Результат — програма ./origin
#
#   1. C++-компілятор (main.cpp) перекладає self_hosted/*.ori -> перше покоління
#   2. перше покоління перекладає той самий код              -> друге покоління
#   3. друге покоління перекладає його ще раз
#
# Якщо кроки 2 і 3 дали однаковий код C++, компілятор справді збирає сам себе.

set -e
cd "$(dirname "$0")"
CXX=${CXX:-c++}
B=build/bootstrap

# C++-компілятор шукає модулі й пише origin.cpp у поточній папці, тому працюємо окремо
rm -rf "$B"
mkdir -p "$B"
cp -R self_hosted "$B/self_hosted"

echo "==> 1/3 Перше покоління: збирає C++-компілятор"
"$CXX" -std=c++17 main.cpp lexer/src/lexer.cpp Interpreter/interpreter.cpp -o $B/stage0
(cd "$B" && ./stage0 self_hosted/main.ori && mv origin.cpp stage1.cpp)
"$CXX" -std=c++17 -I. $B/stage1.cpp -o $B/stage1

echo "==> 2/3 Друге покоління: Origin++ збирає сам себе"
$B/stage1 self_hosted/main.ori $B/stage2.cpp > /dev/null
"$CXX" -std=c++17 -O2 -I. $B/stage2.cpp -o $B/stage2

echo "==> 3/3 Перевірка: друге покоління перекладає себе ще раз"
$B/stage2 self_hosted/main.ori $B/stage3.cpp > /dev/null
if ! cmp -s $B/stage2.cpp $B/stage3.cpp; then
    echo "Помилка: покоління дають різний код. Порівняй $B/stage2.cpp і $B/stage3.cpp"
    exit 1
fi

# Спершу видаляємо стару програму: macOS не запускає файл, переписаний на місці
rm -f origin
cp $B/stage2 origin
echo "==> Готово: ./origin (код збігся, $(wc -l < $B/stage2.cpp | tr -d ' ') рядків C++)"
