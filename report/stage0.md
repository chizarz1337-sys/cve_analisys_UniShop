# Этап 0. Подготовка среды и фиксация исходного состояния

## 1. Цель этапа

Подготовить воспроизводимую среду сборки и тестирования, зафиксировать исходную
(содержащую ошибки) версию проекта, собрать базовые метрики и убедиться, что
инструменты анализа доступны. Все последующие исправления должны вноситься уже
поверх зафиксированного baseline, чтобы этапы с повторным анализом исходной
версии оставались воспроизводимыми.

## 2. Исходное состояние репозитория

| Параметр | Значение |
|---|---|
| Ветка | `master` |
| Коммит baseline | `4cefc72` — `Add UniShop baseline source tree` |
| Тег | `baseline-buggy` (легковесный, указывает на `4cefc72`) |
| Версия проекта в CMake | `0.2.0` |
| Модули | `product`, `cart`, `pricing`, `auth`, `order`, `storage`, `files` |
| Тестовый каркас | `tests/minitest.h`, 3 теста в `tests/test_main.c` |
| Fuzz-harness | `fuzz/fuzz_import.c`, вызывает `us_parse_product_line` |
| Состояние рабочего дерева до этапа | исходники не были отслеживаемы, в git был только `README.md` |

Тег `baseline-buggy` создан до любых изменений исходного кода. Проверка:

```text
$ git log --oneline --decorate
4cefc72 (HEAD -> master, tag: baseline-buggy) Add UniShop baseline source tree
a1a6970 (origin/master, origin/HEAD) Initial commit
```

## 3. Среда

Данные получены из `environment.txt` и `artifacts/stage0/tools.txt`.

| Компонент | Версия / значение |
|---|---|
| ОС | Fedora Linux 44 |
| Ядро | 7.2.14-200.fc44.x86_64 |
| Архитектура | x86_64 |
| CPU | Intel Core i5-12450H, 12 потоков |
| RAM | 15 GiB |
| GCC | 16.2.1 |
| Clang / LLVM | 22.1.8 |
| CMake | 4.3.0 |
| Ninja | 1.13.2 |
| Cppcheck | 2.22.0 |
| Clang Static Analyzer (`scan-build`) | 22.1.8 |
| clang-tidy | 22.1.8 |
| Valgrind | 3.27.1 |
| gcovr | 8.6 |
| Python | 3.14.8 |
| Git | 2.56.0 |

Обязательные инструменты найдены. Отсутствуют:

| Инструмент | Статус | Решение |
|---|---|---|
| `mull` / `mull-runner` | не установлен | установить до этапа мутационного тестирования |
| `strace` | не установлен | необязателен, для исследования не требуется |

## 4. Конфигурации сборки

В `CMakeLists.txt` уже предусмотрены три основные конфигурации:

| Конфигурация | Ключи CMake | Назначение |
|---|---|---|
| `plain` | `-DCMAKE_BUILD_TYPE=Debug` | обычная сборка, Valgrind |
| `asan` | `-DENABLE_SANITIZERS=ON` | ASan + UBSan, `-O1 -g -fno-omit-frame-pointer` |
| `coverage` | `-DENABLE_COVERAGE=ON` | `--coverage`, отчёты gcovr |
| `fuzz` | `-DBUILD_FUZZERS=ON` + Clang | libFuzzer + ASan + UBSan |

Для воспроизводимости команды вынесены в скрипты:

```bash
tooling/build.sh plain
tooling/build.sh asan
tooling/build.sh coverage
tooling/build.sh fuzz

tooling/run_tests.sh plain
tooling/run_sanitizers.sh
tooling/coverage.sh
tooling/valgrind.sh
tooling/check_tools.sh
```

Все конфигурации собираются без предупреждений компилятора с набором
`-Wall -Wextra -Wpedantic -Wconversion -Wshadow`.

## 5. Результаты baseline

### 5.1 Обычная сборка и тесты

Команды:

```bash
cmake -S . -B build/plain -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/plain
ctest --test-dir build/plain --output-on-failure
./build/plain/unishop_tests
```

Результат: собраны `libunishop.a`, `unishop_tests`, `unishop_cli`; все 3 теста
проходят.

```text
[PASS] test_product_regular_initialization
[PASS] test_regular_cart_subtotal
[PASS] test_regular_total
3 tests, 0 failures
```

CLI:

```text
$ ./build/plain/unishop_cli
order=1 total=6497 status=0
```

Лог: `artifacts/stage0/tests-plain.log`, `artifacts/stage0/cli-baseline.log`.

### 5.2 ASan + UBSan

Команда:

```bash
cmake -S . -B build/asan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_SANITIZERS=ON
cmake --build build/asan
ASAN_OPTIONS=detect_leaks=1:abort_on_error=0:print_stacktrace=1 \
UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=0 \
ctest --test-dir build/asan --output-on-failure
```

Результат: 3 теста проходят, диагностических сообщений ASan/UBSan/LSan нет.
Это ожидаемо: существующие тесты покрывают только штатные сценарии и не
затрагивают уязвимые пути.

Логи: `artifacts/stage0/ctest-asan.log`, `artifacts/stage0/tests-asan.log`.

### 5.3 Покрытие

Команда:

```bash
cmake -S . -B build/coverage -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_COVERAGE=ON
cmake --build build/coverage
ctest --test-dir build/coverage --output-on-failure
gcovr --root . --filter 'src/'
```

Итог по `src/`:

| Метрика | Покрыто | Всего | Процент |
|---|---:|---:|---:|
| Строки | 37 | 248 | 14,9 % |
| Ветви | 21 | 204 | 10,3 % |
| Функции | 5 | 30 | 16,7 % |

По файлам:

| Файл | Строки | Ветви |
|---|---:|---:|
| `src/auth.c` | 0 % | 0 % |
| `src/cart.c` | 50,0 % | 38,5 % |
| `src/files.c` | 0 % | 0 % |
| `src/main.c` | 0 % | 0 % |
| `src/order.c` | 0 % | 0 % |
| `src/pricing.c` | 75,0 % | 35,0 % |
| `src/product.c` | 35,0 % | 25,0 % |
| `src/storage.c` | 0 % | 0 % |

Отчёты:

- `artifacts/stage0/coverage-baseline.txt` — текстовый отчёт по строкам;
- `artifacts/stage0/coverage-baseline-branches.txt` — текстовый отчёт по ветвям;
- `artifacts/stage0/coverage-baseline.html` — HTML-отчёт;
- `artifacts/stage0/coverage-baseline-summary.json` — машинно-читаемая сводка.

### 5.4 Valgrind

Команда:

```bash
valgrind --leak-check=full --show-leak-kinds=all --track-origins=yes \
    --error-exitcode=99 ./build/plain/unishop_tests
```

Результат:

```text
HEAP SUMMARY:
    in use at exit: 0 bytes in 0 blocks
  total heap usage: 1 allocs, 1 frees, 4,096 bytes allocated

All heap blocks were freed -- no leaks are possible
ERROR SUMMARY: 0 errors from 0 contexts
```

Лог: `artifacts/stage0/valgrind-baseline.log`.

## 6. Выводы этапа

1. Исходная версия зафиксирована коммитом `4cefc72` и тегом `baseline-buggy`;
   дальнейшие исправления можно сопоставлять с ней.
2. Все три существующих теста проходят, ASan/UBSan и Valgrind на них молчат.
   Это не свидетельствует об отсутствии ошибок: baseline-набор покрывает лишь
   14,9 % строк и 10,3 % ветвей и не заходит в `auth`, `order`, `storage`,
   `files`.
3. Набор инструментов достаточен для этапов 3.2.2–3.2.7, кроме мутатора:
   `mull`/`mull-runner` нужно установить отдельно.
4. Создана структура `artifacts/` для логов и отчётов; сборка вынесена в
   `tooling/`, каталог `build/` исключён из git.
5. Следующий шаг — карта API и потоков данных (`report/api_map.md`), затем
   модель угроз и тест-план.