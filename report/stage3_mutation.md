# Мутационное тестирование Mull (этап 3.2.7)

## 1. Цель

Оценить чувствительность тестов к изменениям кода настоящим мутатором,
проанализировать не менее 10 мутантов и уничтожить не менее пяти выживших
усилением тестов.

Ранее для быстрой проверки использовался самодельный `tooling/mutate.py`.
После замечания к работе этап переведён на **Mull** — инструмент, указанный
в README, по рецепту из `podman.md`.

## 2. Окружение

| Компонент | Значение |
|---|---|
| Контейнер | `mull-dev`, `docker.io/library/ubuntu:26.04` |
| Clang/LLVM | 21.1.8 |
| Mull | 0.39.1 |
| Плагин | `/usr/lib/mull-ir-frontend-21` |
| CMake / Ninja | 4.2.3 / 1.13.2 |

Установка внутри контейнера:

```bash
podman run -d --name mull-dev -v "$PWD:/workspace:Z" -w /workspace \
  docker.io/library/ubuntu:26.04 sleep infinity
podman exec mull-dev apt-get update
podman exec mull-dev apt-get install -y clang cmake ninja-build curl sudo
podman exec mull-dev bash -lc \
  "curl -1sLf 'https://dl.cloudsmith.io/public/mull-project/mull-stable/setup.deb.sh' | bash"
podman exec mull-dev apt-get install -y mull-21
```

## 3. Интеграция в проект

`mull.yml` ограничивает мутации исходниками:

```yaml
includePaths:
  - .*src/.*
excludePaths:
  - .*tests/.*
```

В `CMakeLists.txt` добавлена опция:

```bash
-DENABLE_MULL=ON -DMULL_PLUGIN=/usr/lib/mull-ir-frontend-21
```

Она включает для библиотеки `-fpass-plugin`, `-grecord-command-line` и
`US_KDF_ITERATIONS=10`. Последнее нужно только для скорости: обычная сборка
по-прежнему использует 10 000 итераций PBKDF2, а мутационному прогону
достаточно 10, потому что стойкость KDF не является предметом мутаций.
В `src/auth.c` макрос обёрнут в `#ifndef`, чтобы его можно было переопределить
только в тестовой конфигурации.

Запуск одной командой:

```bash
tooling/mull.sh
```

Скрипт создаёт контейнер при необходимости, ставит инструменты, собирает
`build/mull` и запускает `mull-runner` с 12 воркерами.

## 4. Результаты

| Прогон | Мутантов | Killed | Survived | Mutation score | Время |
|---|---:|---:|---:|---:|---:|
| до новых тестов | 505 | 367 | 138 | 72 % | 8 с |
| после новых тестов | 505 | **380** | **125** | **75 %** | 7–13 с |
| контрольный с реальным KDF (10 000) | 505 | **380** | **125** | **75 %** | **67 мин 18 с** |

Быстрые прогоны использовали `US_KDF_ITERATIONS=10`, чтобы не ждать
PBKDF2 на каждом мутанте. Контрольный прогон с настоящими 10 000 итерациями
и 10 воркерами дал **тот же результат** (380/505), то есть ускорение не
влияло на mutation score. Он занял 67 минут, потому что один прогон
84 тестов с реальным KDF занимает около 45 секунд; лог —
`artifacts/mull/mull-40m.log`.

Уничтожено **13** дополнительных мутантов (требование — не менее 5).

Выжившие распределены так:

| Файл | Survived |
|---|---:|
| `src/auth.c` | 71 |
| `src/storage.c` | 14 |
| `src/files.c` | 12 |
| `src/cart.c` | 10 |
| `src/order.c` | 8 |
| `src/pricing.c` | 8 |
| `src/product.c` | 2 |

## 5. Разобранные выжившие мутанты

| Место | Мутация | Анализ | Результат |
|---|---|---|---|
| `cart.c:26` | `sku_length > 0` → `>= 0` | пустой SKU проходил проверку | убит `test_cart_rejects_empty_sku` |
| `cart.c:26` | `sku_length < 16` → `<= 16` | SKU без `\0` на 16 байт | убит `test_cart_rejects_unterminated_sku` |
| `cart.c:28` | `price_cents >= 0` → `> 0` | бесплатный товар отвергался | убит `test_cart_accepts_zero_price_and_stock` |
| `cart.c:28` | `stock >= 0` → `> 0` | товар с нулевым остатком отвергался | тот же тест |
| `cart.c:40` | `quantity < 0` → `<= 0` | количество 0 отвергалось | убит `test_cart_accepts_zero_quantity` |
| `product.c:63` | `quantity < 0` → `<= 0` | reserve(0) отвергался | убит `test_product_accepts_zero_quantity` |
| `product.c:74` | `quantity < 0` → `<= 0` | release(0) отвергался | тот же тест |
| `storage.c:32` | `sku_length > 0` → `>= 0` | пустой SKU в репозитории | убит `test_storage_rejects_empty_sku` |
| `storage.c:34` | `price >= 0`/`stock >= 0` → `>` | нулевые цена/остаток | убит `test_storage_accepts_zero_price_and_stock` |
| `order.c:36` | `quantity < 0` → `<= 0` | заказ со строкой quantity 0 | убит `test_order_accepts_zero_quantity_line` |
| `files.c:36` | `price >= 0`/`stock >= 0` → `>` | CSV с нулевой ценой/остатком | убит `test_csv_accepts_zero_price_and_stock` |

Добавленные тесты лежат в `tests/test_mull_regressions.c` (9 тестов).

## 6. Классификация оставшихся выживших

Не все 125 выживших — дефекты тестов. Основные группы:

1. **Эквивалентные мутанты.**
   - `pricing.c:52` `subtotal < 500` → `<= 500`: при ровно 500 оба варианта
     дают скидку 500;
   - `pricing.c:61` `discount > subtotal` → `>=`: при равенстве итоговая
     скидка всё равно ограничивается суммой;
   - `storage.c:115` `matched > capacity` → `>=`: при равенстве возвращается
     то же значение;
   - `order.c:52` `i + 1` → `i - 1`: значение позже перезаписывается
     `order->cart.count = cart->count`.
2. **Непокрытые защитные ветки.**
   - `files.c:116/163` — точная длина пути 1024;
   - `storage.c:213/214` — точные границы длин SKU/name при загрузке;
   - `cart.c:102/106` — точные границы переполнения `int64_t`.
3. **Ветви, требующие fault injection.**
   - ошибки `/dev/urandom`;
   - ошибки `fclose`/`rename`/`fflush`;
   - ошибки записи в CSV.
4. **Мутации в SHA-256/HMAC/PBKDF2.** Большая часть 71 выжившего в
   `auth.c` — циклические сдвиги, XOR и счётчики раундов. Часть из них
   эквивалентна по математике, часть требует эталонных тест-векторов
   SHA-256/HMAC; текущие тесты проверяют поведение аутентификации, а не
   каждый раунд хеша.

## 7. Проверки после изменений

| Проверка | Результат |
|---|---|
| `unishop_tests` | 84 теста, 0 failures |
| ASan + UBSan | 84 теста, 0 диагностик |
| Valgrind | 84 теста; лог `artifacts/valgrind/run-84.log` |
| Покрытие | 93,6 % строк / 83,7 % ветвей / 100 % функций |

## 8. Артефакты

| Путь | Содержимое |
|---|---|
| `mull.yml` | фильтры путей |
| `tooling/mull.sh` | запуск контейнера и Mull |
| `artifacts/mull/mull-cmake.log` | прогон до новых тестов |
| `artifacts/mull/mull-cmake-after.log` | итоговый быстрый прогон |
| `artifacts/mull/mull-40m.log` | контрольный прогон с KDF=10 000 (67 мин) |
| `artifacts/mull/mull.log` | последний прогон `tooling/mull.sh` |
| `tests/test_mull_regressions.c` | тесты по выжившим |

## 9. Выводы

1. Настоящий Mull нашёл **505 мутантов**; исходный набор тестов убивал
   367 (72 %).
2. Анализ 11 выживших показал реальные пробелы: пустой SKU, строки без
   `\0`, нулевые цена/остаток/количество.
3. Добавление 9 тестов подняло score до **75 %** и убило **13** мутантов —
   требование «не менее 5» перевыполнено.
4. Оставшиеся выжившие в основном эквивалентны или требуют fault injection
   и эталонных криптографических векторов; это зафиксировано, а не
   замаскировано.
5. Mull работает воспроизводимо через `tooling/mull.sh`; контейнер и
   версии зафиксированы.