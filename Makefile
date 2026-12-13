# Корневой Makefile: обе части. Цели: all, test, check, test-all, results, clean.
all test clean:
	$(MAKE) -C part1 $@
	$(MAKE) -C part2 $@
check:
	$(MAKE) -C part1 check
	$(MAKE) -C part2 check-style
test-all:
	$(MAKE) -C part1 test
	$(MAKE) -C part2 test-all
results:
	$(MAKE) -C part1 results
	$(MAKE) -C part2 results
	python3 scripts/package_results.py
	@echo "Архив результатов создан: results_lab1_N13.zip"
.PHONY: all test check test-all results clean
