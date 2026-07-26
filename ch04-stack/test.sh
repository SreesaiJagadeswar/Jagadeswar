cat > test.sh << 'EOF'
#!/bin/bash
set -e

echo "=== Building ==="
make clean
make
ls *.ko

echo "=== bitsfeed before bitscore (expect failure) ==="
sudo insmod ./bitsfeed.ko && echo "UNEXPECTED SUCCESS" || echo "OK: unresolved symbols as expected"

echo "=== Loading bitscore then bitsfeed ==="
sudo insmod ./bitscore.ko
sudo insmod ./bitsfeed.ko nsamples=8
dmesg | tail -n 10

echo "=== lsmod dependency check ==="
lsmod | grep bits

echo "=== rmmod bitscore while bitsfeed loaded (expect refusal) ==="
sudo rmmod bitscore && echo "UNEXPECTED SUCCESS" || echo "OK: refused, module in use"

echo "=== Cleanup ==="
sudo rmmod bitsfeed
sudo rmmod bitscore

echo "=== test.sh complete ==="
EOF
chmod +x test.sh
