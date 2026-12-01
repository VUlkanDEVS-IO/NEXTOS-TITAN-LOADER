#include "titan_platform_imports.h"
#include <stdio.h>

int main(void) {
    size_t count = 0;
    DynLibFunction *symbols = titan_platform_base_symbols(&count);
    if (!symbols || count == 0) {
        fputs("Titan provider table unavailable or invalid\\n", stderr);
        return 1;
    }
    for (size_t i = 0; i < count; ++i) {
        if (!symbols[i].symbol || !symbols[i].symbol[0] || symbols[i].func == 0) {
            fputs("Invalid provider entry\\n", stderr);
            return 2;
        }
        puts(symbols[i].symbol);
    }
    return 0;
}
