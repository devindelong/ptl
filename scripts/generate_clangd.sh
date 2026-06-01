#!/bin/bash

# Accept compiler as argument or fallback
CXX=${1:-arm-none-eabi-g++}
CLANGD_FILE=.clangd

# Get the include paths from the compiler
INCLUDE_PATHS=$($CXX -x c++ -E -v - < /dev/null 2>&1 \
  | awk '/#include <...> search starts here:/, /End of search list./' \
  | grep -vE 'starts here|End of search list' \
  | sed -e 's/^ \+//' \
  | awk '{ print "-isystem\n  " $0 }')

# Write the .clangd file
cat > "$CLANGD_FILE" <<EOF
CompileFlags:
  CompilationDatabase: build/release
  Add:
    - --target=arm-none-eabi
    - -mcpu=cortex-m0plus
    - -mthumb
    - -stdlib=libstdc++
$(echo "$INCLUDE_PATHS" | sed 's/^/    - /')
Diagnostics:
  Suppress: ["-Wunknown-attributes"]
EOF

echo "✅ Generated $CLANGD_FILE using $CXX"
