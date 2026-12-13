#!/bin/bash
# Проверка: сегмент GNU_STACK не исполняемый (флаги RW, без E) во всех переданных файлах.
rc=0
for f in "$@"; do
  line=$(readelf -lW "$f" | grep GNU_STACK)
  if echo "$line" | grep -q 'RWE'; then echo "EXEC STACK: $f: $line"; rc=1
  elif [ -z "$line" ]; then echo "NO GNU_STACK: $f"; rc=1
  else echo "OK: $f — стек неисполняемый ($(echo "$line" | awk '{print $(NF-1)}'))"; fi
done
exit $rc
