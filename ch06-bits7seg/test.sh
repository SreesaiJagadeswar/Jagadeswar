#!/bin/bash
set -e

DEV=/dev/bits7seg
SYSFS=/sys/class/bits7seg

echo "=== Writing distinct digits to each minor ==="
for i in 0 1 2 3; do
	digit=$(( (i + 1) % 10 ))
	echo -n "$digit" | sudo tee ${DEV}${i} > /dev/null
	echo "wrote $digit to ${DEV}${i}"
done

echo
echo "=== Reading back each minor ==="
for i in 0 1 2 3; do
	echo -n "${DEV}${i}: "
	sudo cat ${DEV}${i}
done

echo
echo "=== Poking digit through sysfs on minor 2 ==="
echo 5 | sudo tee ${SYSFS}/bits7seg2/digit > /dev/null
sudo cat ${SYSFS}/bits7seg2/digit
sudo cat ${DEV}2

echo
echo "=== Demonstrating -EINVAL on invalid write ==="
if echo -n "x" | sudo tee ${DEV}0 > /dev/null 2>&1; then
	echo "UNEXPECTED: write of 'x' succeeded"
else
	echo "OK: write of 'x' correctly rejected"
fi

echo
echo "=== All checks completed ==="
