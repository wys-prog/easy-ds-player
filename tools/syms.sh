arm-none-eabi-nm -C -S --size-sort --radix=d $(find . -name '*.o') \
    | awk '$2 ~ /^[0-9]+$/ && $2 > 0' \
    | sort -k2,2nr \
    | awk '{printf "%8.8f KB  %s\n", $2/1024, substr($0,index($0,$3))}'