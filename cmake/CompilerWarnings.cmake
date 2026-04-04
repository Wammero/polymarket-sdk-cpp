function(polymarket_set_warnings target)
    target_compile_options(${target} PRIVATE
        $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:
            -Wall -Wextra -Wpedantic -Werror
            -Wconversion -Wsign-conversion
            -Wshadow -Wnon-virtual-dtor
            -Wold-style-cast -Wcast-align
            -Woverloaded-virtual -Wformat=2
            -Wnull-dereference
            -Wdouble-promotion
        >
        $<$<CXX_COMPILER_ID:MSVC>:
            /W4 /WX /permissive-
            /w14242 /w14254 /w14263 /w14265
            /w14287 /w14296 /w14311 /w14826
            /w14928
        >
    )
endfunction()
