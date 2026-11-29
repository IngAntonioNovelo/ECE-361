/* Report interface: caller-selected window and caller-owned output stream. */
#ifndef REPORT_H
#define REPORT_H

#include "store.h"
#include <stdio.h>

/* Default window and global reading-number cadence required by the assignment. */
enum { REPORT_DEFAULT_WINDOW = 30, REPORT_INTERVAL = 10 };

/* Print moving averages from records visited in timestamp order.
   At reading numbers 10, 20, ... print only if the last window_size readings
   are available. Format: YYYY-MM-DD HH:MM:SS average=21.0000

   Use REPORT_DEFAULT_WINDOW for the standard report. Empty/short stores print
   nothing. Return 0 on success; -1 for NULL arguments, zero/oversized window,
   allocation failure, nonfinite temperature, UTC conversion, or stream errors.
   Output may be partial on failure. The caller owns and closes output. */
int report_write(const store_t *store, size_t window_size, FILE *output);

#endif
