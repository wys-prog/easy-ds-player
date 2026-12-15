arm-none-eabi-nm -C -S --size-sort --radix=d $(find ../ -name '*.o') \
    | awk '$2 > 0 && ($3 == "b" || $3 == "d" || $3 == "r" || $3 == "v")' \
    | sort -k2,2nr \
    | awk '{printf "%8.2f KB  %s\n", $2/1024, substr($0,index($0,$3))}'