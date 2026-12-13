#!/usr/bin/env python3
"""Package the generated results of both lab parts without path collisions."""

from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = ROOT / "results_lab1_N13.zip"
RESULT_DIRS = (ROOT / "part1" / "results", ROOT / "part2" / "results")


def main() -> int:
    missing = [directory for directory in RESULT_DIRS if not directory.is_dir()]
    if missing:
        for directory in missing:
            print(f"ОШИБКА: каталог результатов не найден: {directory.relative_to(ROOT)}")
        return 1

    files = [
        path
        for directory in RESULT_DIRS
        for path in sorted(directory.rglob("*"))
        if path.is_file()
    ]
    if not files:
        print("ОШИБКА: каталоги результатов не содержат файлов")
        return 1

    with ZipFile(ARCHIVE, "w", compression=ZIP_DEFLATED, compresslevel=9) as archive:
        for path in files:
            archive.write(path, arcname=path.relative_to(ROOT).as_posix())

    print(f"Архив результатов создан: {ARCHIVE.name} ({len(files)} файлов)")
    print("Пути внутри архива разделены по частям: part1/results/ и part2/results/")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
