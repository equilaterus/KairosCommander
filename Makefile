.PHONY: all test run clean

all:
	sh run/build-linux.sh

test:
	sh run/test-linux.sh

run: all
	sh run/run-linux.sh

clean:
	rm -rf bin/dbg-linux bin/tests-linux bin/lib
