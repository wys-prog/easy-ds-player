FLAGS_PLUS="-Og -g3 -fno-omit-frame-pointer"
#FLAGS_PLUS="-Oz"

cd /Users/wys/Documents/ends/
xmake
arm-none-eabi-g++ $(find . -name '*.o') -flto -mthumb -specs=/opt/devkitpro/calico/share/ds9.specs \
-L/opt/devkitpro/libnds/lib -L/opt/devkitpro/calico/lib \
-L/System/Volumes/Data/opt/devkitpro/portlibs/nds/lib/ -lnds9 -lfat -lcalico_ds9 -o easy-ds-player.elf \
-Wl,--gc-sections -fno-rtti -fno-exceptions -Wl,-Map,easy-ds-player.map,--print-memory-usage,--cref \
"-fno-rtti"  "-fno-unroll-loops" "-fno-use-cxa-atexit" \
"-fno-ident" "-fmerge-all-constants" "-ffunction-sections" "-fdata-sections" "-fvisibility=hidden"  \
-Wl,--relax "-fno-rtti" "-fno-unroll-loops" "-fno-use-cxa-atexit" \
 "-fno-ident" "-fmerge-all-constants" "-ffunction-sections" \
"-fdata-sections" "-fvisibility=hidden" "-fno-unwind-tables" "-fno-asynchronous-unwind-tables"  \
"-fno-threadsafe-statics" "-fno-omit-frame-pointer" "-fno-jump-tables"  \
"-fno-peel-loops" "-fno-exceptions"  $FLAGS_PLUS
ndstool -c easy-ds-player.nds  -9 easy-ds-player.elf  -7 /opt/devkitpro/calico/bin/ds7_maine.elf

# 
# 
# 