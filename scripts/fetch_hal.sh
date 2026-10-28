#!/bin/sh
# fetch_hal.sh -- pull ST's HAL + CMSIS into third_party/ at pinned commits.
# third_party/ is gitignored; run this once before `make firmware`.
set -e
cd "$(dirname "$0")/.."
mkdir -p third_party
fetch() {   # name commit
    if [ ! -d "third_party/$1" ]; then
        git clone -q https://github.com/STMicroelectronics/$1.git "third_party/$1"
    fi
    git -C "third_party/$1" checkout -q "$2"
}
fetch stm32f1xx_hal_driver bd368aa335c529641d2e567574885e02deacc64a
fetch cmsis_device_f1      c8e9a4a4f16b6d2cb2a2083cbe5161025280fb22
fetch cmsis_core           01d18147527e30ed69ace1cb03b818de78bc7062
echo "HAL ready in third_party/"
