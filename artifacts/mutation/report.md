# Результаты мутационного тестирования

| ID | Файл:строка | Мутация | Статус |
|---|---|---|---|
| M01 | `src/pricing.c:49` | SAVE10 threshold becomes exclusive | **killed** |
| M02 | `src/pricing.c:66` | free shipping threshold becomes exclusive | **killed** |
| M03 | `src/pricing.c:40` | tax upper bound becomes exclusive | **killed** |
| M04 | `src/cart.c:46` | quantity overflow boundary becomes strict | **killed** |
| M05 | `src/cart.c:54` | cart capacity check allows one extra line | **killed** |
| M06 | `src/product.c:66` | reservation of the whole stock is rejected | **killed** |
| M07 | `src/product.c:77` | release boundary becomes strict | **killed** |
| M08 | `src/order.c:28` | 32-byte username passes the length check | **killed** |
| M09 | `src/order.c:31` | full 16-line cart is rejected | **killed** |
| M10 | `src/storage.c:126` | saving a full 32-product repository is rejected | **killed** |
| M11 | `src/storage.c:197` | loading exactly 32 records is rejected | **killed** |
| M12 | `src/files.c:183` | read errors are ignored during backup | **killed** |
| M13 | `src/cart.c:27` | cart accepts a non-terminated 64-byte name | **killed** |
| M14 | `src/storage.c:32` | repository accepts a non-terminated 16-byte SKU | **killed** |
| M15 | `src/auth.c:454` | lockout happens only after the sixth failure | **killed** |
| M16 | `src/files.c:254` | parser accepts a 96-byte line | **killed** |
| M17 | `src/files.c:58` | CSV no longer escapes the '-' formula prefix | **killed** |
| M18 | `src/cart.c:75` | cart removal copies one extra element | **survived** |
| M19 | `src/auth.c:13` | reset token loses one byte | **killed** |
| M20 | `src/product.c:51` | 64-byte product name is accepted | **killed** |

Проанализировано: 20; killed: 19; survived: 1.
