/*
 * Plotter module - Separate from Windows headers to avoid symbol conflicts
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "pbPlots.h"
#include "supportLib.h"
#include "plotter.h"

void plotSignalToPNG(const char *pngFilename, int16_t *samples, uint32_t count) {
    // Convert int16_t samples to double arrays for pbPlots
    double *x = (double *)malloc(count * sizeof(double));
    double *y = (double *)malloc(count * sizeof(double));

    if (x == NULL || y == NULL) {
        fprintf(stderr, "Error: Memory allocation failed for plotting\n");
        free(x);
        free(y);
        return;
    }

    for (uint32_t i = 0; i < count; i++) {
        x[i] = (double)i;         // X axis: Sample index
        y[i] = (double)samples[i]; // Y axis: Amplitude (-32768 to 32767)
    }

    // Create canvas
    RGBABitmapImageReference *canvasReference = CreateRGBABitmapImageReference();
    if (canvasReference == NULL) {
        fprintf(stderr, "Error: Failed to create canvas\n");
        free(x);
        free(y);
        return;
    }

    // Draw scatter plot (width: 1200px, height: 600px)
    DrawScatterPlot(canvasReference, 1200, 600, x, count, y, count);

    // Convert to PNG
    size_t length;
    double *pngData = ConvertToPNG(&length, canvasReference->image);
    if (pngData == NULL) {
        fprintf(stderr, "Error: Failed to convert to PNG\n");
        free(x);
        free(y);
        DeleteImage(canvasReference->image);
        free(canvasReference);
        return;
    }

    // Write to file
    WriteToFile(pngData, length, (char *)pngFilename);

    // Clean up
    free(x);
    free(y);
    DeleteImage(canvasReference->image);
    free(canvasReference);
    free(pngData);

    printf("Signal plot saved as '%s'\n", pngFilename);
}
