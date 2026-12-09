#!/usr/bin/env python3
"""Minimal mutation runner for UniShop (stage 3.2.7).

Mull is not available in the Fedora 44 environment, so this script applies
curated single-line mutations, rebuilds the test binary and records whether
the test suite kills the mutant.

Usage:
    tooling/mutate.py [--only M01,M02] [--build-dir build/mutation]

Artifacts:
    artifacts/mutation/report.md
    artifacts/mutation/report.json
    artifacts/mutation/<id>.diff
    artifacts/mutation/<id>.log
"""

from __future__ import annotations

import argparse
import difflib
import json
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BUILD_DIR = ROOT / "build" / "mutation"
OUT_DIR = ROOT / "artifacts" / "mutation"

# One entry = one mutant. `find` must occur on `line` and be unique in the file.
MUTANTS = [
    {
        "id": "M01",
        "file": "src/pricing.c",
        "line": 49,
        "find": "subtotal >= 10000",
        "replace": "subtotal > 10000",
        "description": "SAVE10 threshold becomes exclusive",
    },
    {
        "id": "M02",
        "file": "src/pricing.c",
        "line": 66,
        "find": "discounted >= 5000",
        "replace": "discounted > 5000",
        "description": "free shipping threshold becomes exclusive",
    },
    {
        "id": "M03",
        "file": "src/pricing.c",
        "line": 40,
        "find": "tax_basis_points > 10000",
        "replace": "tax_basis_points >= 10000",
        "description": "tax upper bound becomes exclusive",
    },
    {
        "id": "M04",
        "file": "src/cart.c",
        "line": 46,
        "find": "quantity > INT_MAX - cart->lines[i].quantity",
        "replace": "quantity >= INT_MAX - cart->lines[i].quantity",
        "description": "quantity overflow boundary becomes strict",
    },
    {
        "id": "M05",
        "file": "src/cart.c",
        "line": 54,
        "find": "cart->count >= US_CART_MAX",
        "replace": "cart->count > US_CART_MAX",
        "description": "cart capacity check allows one extra line",
    },
    {
        "id": "M06",
        "file": "src/product.c",
        "line": 66,
        "find": "quantity > product->stock",
        "replace": "quantity >= product->stock",
        "description": "reservation of the whole stock is rejected",
    },
    {
        "id": "M07",
        "file": "src/product.c",
        "line": 77,
        "find": "quantity > INT_MAX - product->stock",
        "replace": "quantity >= INT_MAX - product->stock",
        "description": "release boundary becomes strict",
    },
    {
        "id": "M08",
        "file": "src/order.c",
        "line": 28,
        "find": "username_length >= US_USER_MAX",
        "replace": "username_length > US_USER_MAX",
        "description": "32-byte username passes the length check",
    },
    {
        "id": "M09",
        "file": "src/order.c",
        "line": 31,
        "find": "cart->count > US_CART_MAX",
        "replace": "cart->count >= US_CART_MAX",
        "description": "full 16-line cart is rejected",
    },
    {
        "id": "M10",
        "file": "src/storage.c",
        "line": 126,
        "find": "repo->count > US_PRODUCTS_MAX",
        "replace": "repo->count >= US_PRODUCTS_MAX",
        "description": "saving a full 32-product repository is rejected",
    },
    {
        "id": "M11",
        "file": "src/storage.c",
        "line": 197,
        "find": "version != US_STORAGE_VERSION || count > US_PRODUCTS_MAX",
        "replace": "version != US_STORAGE_VERSION || count >= US_PRODUCTS_MAX",
        "description": "loading exactly 32 records is rejected",
    },
    {
        "id": "M12",
        "file": "src/files.c",
        "line": 183,
        "find": "if (ferror(input)) {",
        "replace": "if (0) {",
        "description": "read errors are ignored during backup",
    },
    {
        "id": "M13",
        "file": "src/cart.c",
        "line": 27,
        "find": "name_length < US_NAME_MAX",
        "replace": "name_length <= US_NAME_MAX",
        "description": "cart accepts a non-terminated 64-byte name",
    },
    {
        "id": "M14",
        "file": "src/storage.c",
        "line": 32,
        "find": "sku_length < US_SKU_MAX",
        "replace": "sku_length <= US_SKU_MAX",
        "description": "repository accepts a non-terminated 16-byte SKU",
    },
    {
        "id": "M15",
        "file": "src/auth.c",
        "line": 454,
        "find": "user->failed_attempts >= 5U",
        "replace": "user->failed_attempts > 5U",
        "description": "lockout happens only after the sixth failure",
    },
    {
        "id": "M16",
        "file": "src/files.c",
        "line": 254,
        "find": "size >= sizeof(buffer)",
        "replace": "size > sizeof(buffer)",
        "description": "parser accepts a 96-byte line",
    },
    {
        "id": "M17",
        "file": "src/files.c",
        "line": 58,
        "find": "*cursor == '=' || *cursor == '+' || *cursor == '-' || *cursor == '@'",
        "replace": "*cursor == '=' || *cursor == '+' || *cursor == '@'",
        "description": "CSV no longer escapes the '-' formula prefix",
    },
    {
        "id": "M18",
        "file": "src/cart.c",
        "line": 75,
        "find": "(cart->count - i - 1)",
        "replace": "(cart->count - i)",
        "description": "cart removal copies one extra element",
    },
    {
        "id": "M19",
        "file": "src/auth.c",
        "line": 13,
        "find": "#define US_RESET_TOKEN_BYTES 15U",
        "replace": "#define US_RESET_TOKEN_BYTES 14U",
        "description": "reset token loses one byte",
    },
    {
        "id": "M20",
        "file": "src/product.c",
        "line": 51,
        "find": "name_length >= US_NAME_MAX",
        "replace": "name_length > US_NAME_MAX",
        "description": "64-byte product name is accepted",
    },
]


def run(command: list[str], timeout: int = 180) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        command,
        cwd=ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        timeout=timeout,
    )


def configure(build_dir: pathlib.Path) -> None:
    result = run(
        [
            "cmake",
            "-S",
            str(ROOT),
            "-B",
            str(build_dir),
            "-G",
            "Ninja",
            "-DCMAKE_BUILD_TYPE=Debug",
        ]
    )
    if result.returncode != 0:
        print(result.stdout)
        raise SystemExit("cmake configure failed")


def apply_mutant(mutant: dict[str, object]) -> tuple[pathlib.Path, bytes]:
    path = ROOT / str(mutant["file"])
    original = path.read_bytes()
    text = original.decode("utf-8")
    lines = text.splitlines(keepends=True)
    index = int(mutant["line"]) - 1
    find = str(mutant["find"])
    replace = str(mutant["replace"])

    if find not in lines[index]:
        raise SystemExit(
            f"{mutant['id']}: line {mutant['line']} does not contain {find!r}"
        )
    if text.count(find) != 1:
        raise SystemExit(f"{mutant['id']}: {find!r} is not unique in {path}")

    lines[index] = lines[index].replace(find, replace, 1)
    path.write_text("".join(lines), encoding="utf-8")
    return path, original


def restore(path: pathlib.Path, original: bytes) -> None:
    path.write_bytes(original)


def diff_for(mutant: dict[str, object], original: bytes, mutated: bytes) -> str:
    name = str(mutant["file"])
    return "".join(
        difflib.unified_diff(
            original.decode("utf-8").splitlines(keepends=True),
            mutated.decode("utf-8").splitlines(keepends=True),
            fromfile=f"a/{name}",
            tofile=f"b/{name}",
            n=2,
        )
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--only", help="comma-separated mutant ids")
    parser.add_argument("--build-dir", default=str(BUILD_DIR))
    args = parser.parse_args()

    build_dir = pathlib.Path(args.build_dir)
    if not build_dir.is_absolute():
        build_dir = ROOT / build_dir
    OUT_DIR.mkdir(parents=True, exist_ok=True)

    selected_ids = None
    if args.only:
        selected_ids = {item.strip() for item in args.only.split(",") if item.strip()}

    configure(build_dir)
    report = []

    for mutant in MUTANTS:
        if selected_ids is not None and mutant["id"] not in selected_ids:
            continue

        mutant_id = str(mutant["id"])
        print(f"== {mutant_id}: {mutant['description']} ==")
        path, original = apply_mutant(mutant)
        mutated = path.read_bytes()
        (OUT_DIR / f"{mutant_id}.diff").write_text(
            diff_for(mutant, original, mutated), encoding="utf-8"
        )

        try:
            build = run(["cmake", "--build", str(build_dir)], timeout=180)
            if build.returncode != 0:
                status = "build-error"
                log = build.stdout
            else:
                tests = run(
                    [str(build_dir / "unishop_tests")], timeout=180
                )
                status = "killed" if tests.returncode != 0 else "survived"
                log = tests.stdout
        finally:
            restore(path, original)

        (OUT_DIR / f"{mutant_id}.log").write_text(log, encoding="utf-8")
        print(f"   {status}")
        report.append(
            {
                "id": mutant_id,
                "file": mutant["file"],
                "line": mutant["line"],
                "description": mutant["description"],
                "find": mutant["find"],
                "replace": mutant["replace"],
                "status": status,
            }
        )

    (OUT_DIR / "report.json").write_text(
        json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8"
    )

    lines = [
        "# Результаты мутационного тестирования",
        "",
        "| ID | Файл:строка | Мутация | Статус |",
        "|---|---|---|---|",
    ]
    for item in report:
        lines.append(
            f"| {item['id']} | `{item['file']}:{item['line']}` | "
            f"{item['description']} | **{item['status']}** |"
        )
    survived = [item["id"] for item in report if item["status"] == "survived"]
    killed = [item["id"] for item in report if item["status"] == "killed"]
    lines += [
        "",
        f"Проанализировано: {len(report)}; killed: {len(killed)}; "
        f"survived: {len(survived)}.",
    ]
    (OUT_DIR / "report.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))

    restore_build = run(["cmake", "--build", str(build_dir)], timeout=180)
    if restore_build.returncode != 0:
        print(restore_build.stdout)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())