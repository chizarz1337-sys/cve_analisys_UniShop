# UniShop: анализ кода и тестирование

Учебный проект на C11: библиотека и CLI магазина, намеренно содержащий
ошибки управления памятью, арифметики, состояний, файловых операций и
безопасности. В репозитории собраны исправленная версия, тесты, fuzz-цель,
инструменты анализа и отчёты по этапам курсовой работы.

## Сборка и тесты

```bash
cmake -S . -B build/plain -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/plain
ctest --test-dir build/plain --output-on-failure
```

## Санитайзеры и Valgrind

```bash
tooling/run_sanitizers.sh   # ASan + UBSan
tooling/valgrind.sh         # memcheck
```

## Покрытие

```bash
tooling/coverage.sh
# HTML: artifacts/coverage/index.html
```

## Статический анализ

```bash
tooling/static.sh current
tooling/static.sh baseline   # worktree baseline-buggy
```

## Фаззинг

```bash
tooling/fuzz.sh 1000000      # 1 млн итераций
tooling/fuzz.sh 100000000    # расширенный прогон
```

Цель `fuzz_import` принимает корпус `fuzz/corpus/` и пишет артефакты в
`artifacts/fuzz/`.

## Мутационное тестирование

```bash
tooling/mull.sh
```

Mull запускается в контейнере `mull-dev` по инструкции из `podman.md`:
Ubuntu 26.04, Clang 21, Mull 0.39.1. Результаты — `artifacts/mull/`.

## Отчёты

- `report/stage0.md` — baseline, среда, первые результаты;
- `report/api_map.md` — карта API и потоков данных;
- `report/threat_model.md` — модель угроз;
- `report/test_plan.md` — 58 тестовых условий;
- `report/defect_registry.md` — 44 подтверждённых дефекта;
- `report/stage3_static.md` — статический анализ;
- `report/stage3_fuzz.md` — фаззинг;
- `report/stage3_mutation.md` — мутации;
- `report/stage3_coverage.md` — покрытие и непокрытые пути;
- `report/stage3_ai.md`, `report/stage3_ai_auto.md` — применение ИИ;
- `report/stage3_comparison.md` — сравнение подходов;
- `report/final_report.md` — итоговый отчёт.

Исходная версия с дефектами доступна по тегу `baseline-buggy`.
Проект следует запускать только в изолированной среде без реальных данных
и секретов.