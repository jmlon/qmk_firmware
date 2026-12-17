// SPDX-License-Identifier: GPL-2.0-or-later
//
// Placeholder matrix: no keys until the real rows/columns are traced (see the
// "discovery" keymap). Leaves every candidate pin untouched.
#include "matrix.h"

void matrix_init_custom(void) {}

bool matrix_scan_custom(matrix_row_t current_matrix[]) {
    (void)current_matrix;
    return false;
}
