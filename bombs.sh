arm-none-eabi-nm -C -S --size-sort --radix=d $(find . -name '*.o') \
    | awk '$2 ~ /^[0-9]+$/ && $2 > 0 && ($3 == "T" || $3 == "t")' \
    | sort -k2,2nr \
    | head -50 \
    | awk '{printf "%8.2f KB  %s\n", $2/1024, substr($0,index($0,$3))}'