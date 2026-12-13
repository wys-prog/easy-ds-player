cp scripts/pnglibconf.h.prebuilt pnglibconf.h
export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM

CC=$DEVKITARM/bin/arm-none-eabi-gcc

mkdir -p build-nds
for f in *.c; do
    echo "Compiling $f"

    $CC \
        -c "$f" \
        -o "build-nds/${f%.c}.o" \
        -O2 \
        -mcpu=arm946e-s \
        -mthumb-interwork \
        -ffunction-sections \
        -fdata-sections \
        -I. \
        -I../zlib
done