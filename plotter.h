#ifndef PLOTTER_H
#define PLOTTER_H

#include <stdint.h>

// Function to plot WAV signal to PNG file
void plotSignalToPNG(const char *pngFilename, int16_t *samples, uint32_t count);

#endif // PLOTTER_H
