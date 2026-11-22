
function make {
    echo /usr/bin/make -j12 -f Makefile.win "$@" # debug
    /usr/bin/make -j12 -f Makefile.win "$@"
}

# wrapper for better output
function cl.exe {
    command cl.exe "$@" 2>&1 | awk '{print "> "$0"\n";}' | head -n-1
    return "${PIPESTATUS[0]}"
}
export -f cl.exe

function msvc_json_to_dep {
    local target="$1"
    local json_file="$2"
    local dep_file="$3"
    local content; content=$(jq -r --arg target "$target" '
      [.Data.Includes[] | select(test("program files"; "i") | not) | gsub("\\\\"; "/")] as $deps
      | if ($deps | length) > 0 then
          "\($target): " + ($deps | join(" \\\n ")) + "\n" + ($deps | map(. + ":") | join("\n"))
        else
          ""
        end
    ' "$json_file") || return $?

    printf '%s\n' "$content" > "$dep_file"
}
export -f msvc_json_to_dep
