#!/bin/bash

# Accept compiler as argument or fallback
CXX=${1:-arm-none-eabi-g++}
CLANGD_FILE=.clangd

# Get the compiler's system include directories: the lines between "#include <...>
# search starts here:" and "End of search list." in its -v output.
INCLUDE_DIRS=$($CXX -x c++ -E -v - < /dev/null 2>&1 \
  | awk '/^End of search list/ { inside = 0 }
         inside { sub(/^[[:space:]]+/, ""); print }
         /^#include <...> search starts here:/ { inside = 1 }')

# Turn them into .clangd list items, with each path normalized (GCC prints them with
# ".." components, e.g. .../bin/../lib/gcc/...). A directory that doesn't exist is
# kept as printed.
#     - -isystem
#     - /path/to/include
INCLUDE_PATHS=""
while IFS= read -r dir; do
  [ -n "$dir" ] || continue
  dir=$(cd "$dir" 2>/dev/null && pwd -P || printf '%s' "$dir")
  INCLUDE_PATHS+="    - -isystem"$'\n'"    - $dir"$'\n'
done <<< "$INCLUDE_DIRS"
INCLUDE_PATHS=${INCLUDE_PATHS%$'\n'}

# Write the .clangd file
cat > "$CLANGD_FILE" <<EOF
CompileFlags:
  Add:
    - --target=arm-none-eabi
    - -mthumb
    - -stdlib=libstdc++
$INCLUDE_PATHS
Diagnostics:
  Suppress: ["-Wunknown-attributes"]
EOF

echo "✅ Generated $CLANGD_FILE using $CXX"
