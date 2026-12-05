#include "draw.h"
/* Only the drawing backend crosses the WebAssembly boundary. */
#define IMPORT(fn) extern __typeof__(fn) fn __attribute__((import_module("env"), import_name(#fn)))
IMPORT(shelf_box);
IMPORT(shelf_fade);
IMPORT(shelf_oval);
IMPORT(shelf_type);
