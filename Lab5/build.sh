#!/usr/bin/env bash
set -euo pipefail
CXX=${CXX:-g++}
for width in 2 4 8 16; do
  echo "Building VECTOR_WIDTH=${width} ..."
  "$CXX" -std=c++17 -O2 -Wall -Wextra -pedantic -DVECTOR_WIDTH="$width" \
    main.cpp CS149intrin.cpp logger.cpp -o "myexp_w${width}"
done
echo "Build completed."
