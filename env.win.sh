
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
