/*
 * WAV Audio File Analyzer and Player
 * (Fixed + Performance Optimized)
 *
 * Optimizasyonlar:
 *  1. reconstruct(): O(n·lowCount) → O(n·2·W)  — pencereli sinc
 *  2. Sinc LUT: sin/cos hesabı yerine önceden hesaplanmış tablo
 *  3. saveReconstructedWAV(): subchunkSize hata düzeltmesi
 *  4. Tüm dosya işlenir (önceki kod 240000 örnekle sınırlandırıyordu)
 */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <wchar.h>

#ifndef M_PI
    #define M_PI 3.14159265358979323846
#endif

#ifdef _WIN32
    #include <windows.h>
    #include <mmsystem.h>
    #pragma comment(lib, "winmm.lib")
#endif

#include "plotter.h"

// =============================================================================
// SINC LUT (Look-Up Table)
// =============================================================================

#define SINC_WINDOW   32        // Her yana kaç komşu (toplam 2·W nokta)
#define SINC_LUT_RES  8192      // LUT çözünürlüğü (her birim aralıkta kaç nokta)

// LUT boyutu: [0 .. SINC_WINDOW] aralığı → SINC_WINDOW·SINC_LUT_RES + 1 eleman
static double g_sincLUT[SINC_WINDOW * SINC_LUT_RES + 1];
static int    g_lutReady = 0;

static double windowedSinc(double x) {
    if (fabs(x) >= SINC_WINDOW) return 0.0;
    double s = (fabs(x) < 1e-9) ? 1.0 : sin(M_PI * x) / (M_PI * x);
    double w = 0.5 * (1.0 + cos(M_PI * x / SINC_WINDOW)); // Hann penceresi
    return s * w;
}

void buildSincLUT(void) {
    if (g_lutReady) return;
    int total = SINC_WINDOW * SINC_LUT_RES;
    for (int i = 0; i <= total; i++)
        g_sincLUT[i] = windowedSinc((double)i / SINC_LUT_RES);
    g_lutReady = 1;
}

/* LUT'tan değer oku — aralarını lineer interpolasyon ile doldur */
static inline double sincLUT(double x) {
    double ax = fabs(x);
    if (ax >= SINC_WINDOW) return 0.0;
    double pos  = ax * SINC_LUT_RES;
    int    i0   = (int)pos;
    double frac = pos - i0;
    return g_sincLUT[i0] * (1.0 - frac) + g_sincLUT[i0 + 1] * frac;
}

// =============================================================================
// WAV FILE STRUCTURE
// =============================================================================

#pragma pack(push, 1)
typedef struct {
    char     chunkID[4];
    uint32_t chunkSize;
    char     format[4];
    char     subchunkID[4];
    uint32_t subchunkSize;
    uint16_t audioFormat;
    uint16_t numChannels;
    uint32_t sampleRate;
    uint32_t byteRate;
    uint16_t bytePerBlock;
    uint16_t bitsPerSample;
    char     dataID[4];
    uint32_t dataSize;
} WAV_HEADER;
#pragma pack(pop)

// =============================================================================
// WAV OKUMA
// =============================================================================

int readWAVHeader(const char *filename, WAV_HEADER *header, long *dataOffset) {
    FILE *file = fopen(filename, "rb");
    if (!file) { perror("Error: Cannot open file"); return 0; }

    if (fread(header->chunkID,    4, 1, file) != 1 ||
        fread(&header->chunkSize, 4, 1, file) != 1 ||
        fread(header->format,     4, 1, file) != 1)
    {
        fprintf(stderr, "Error: Failed to read RIFF header\n");
        fclose(file); return 0;
    }

    if (strncmp(header->chunkID, "RIFF", 4) || strncmp(header->format, "WAVE", 4)) {
        fprintf(stderr, "Error: Not a valid WAVE file\n");
        fclose(file); return 0;
    }

    int fmtFound = 0, dataFound = 0;
    char id[4]; uint32_t size;

    while (fread(id, 4, 1, file) == 1) {
        if (fread(&size, 4, 1, file) != 1) {
            fprintf(stderr, "Error: Unexpected end of file\n");
            fclose(file); return 0;
        }
        if (!strncmp(id, "fmt ", 4)) {
            memcpy(header->subchunkID, id, 4);
            header->subchunkSize = size;
            if (fread(&header->audioFormat,  2, 1, file) != 1 ||
                fread(&header->numChannels,   2, 1, file) != 1 ||
                fread(&header->sampleRate,    4, 1, file) != 1 ||
                fread(&header->byteRate,      4, 1, file) != 1 ||
                fread(&header->bytePerBlock,  2, 1, file) != 1 ||
                fread(&header->bitsPerSample, 2, 1, file) != 1)
            {
                fprintf(stderr, "Error: Failed to read fmt chunk\n");
                fclose(file); return 0;
            }
            if (size > 16) fseek(file, (long)(size - 16), SEEK_CUR);
            fmtFound = 1;
        } else if (!strncmp(id, "data", 4)) {
            memcpy(header->dataID, id, 4);
            header->dataSize = size;
            *dataOffset = ftell(file);
            dataFound = 1;
            break;
        } else {
            printf("Skipping chunk: %.4s (%u bytes)\n", id, size);
            fseek(file, (long)(size + (size & 1)), SEEK_CUR);
        }
    }

    fclose(file);
    if (!fmtFound)  { fprintf(stderr, "Error: fmt chunk not found\n");  return 0; }
    if (!dataFound) { fprintf(stderr, "Error: data chunk not found\n"); return 0; }
    return 1;
}

uint8_t *readWAVData(const char *filename, long dataOffset, uint32_t dataSize) {
    if (!dataSize) { fprintf(stderr, "Error: data chunk is empty\n"); return NULL; }
    FILE *file = fopen(filename, "rb");
    if (!file) { perror("Error: Cannot open file"); return NULL; }
    if (fseek(file, dataOffset, SEEK_SET)) {
        fprintf(stderr, "Error: Failed to seek\n"); fclose(file); return NULL;
    }
    uint8_t *buf = malloc(dataSize);
    if (!buf) { fprintf(stderr, "Error: malloc failed\n"); fclose(file); return NULL; }
    if (fread(buf, dataSize, 1, file) != 1) {
        fprintf(stderr, "Error: Failed to read audio data\n");
        free(buf); fclose(file); return NULL;
    }
    fclose(file);
    return buf;
}

// =============================================================================
// DECIMATION
// =============================================================================

void downSample(const int16_t *original, uint32_t originalCount, int step,
                double *downsampled, uint32_t *downsampledCount) {
    uint32_t count = 0;
    for (uint32_t i = 0; i < originalCount; i += step)
        downsampled[count++] = (double)original[i];
    *downsampledCount = count;
}

// =============================================================================
// RECONSTRUCT — O(n · 2·W)  [ANA OPTİMİZASYON]
//
// Eski kod her n için tüm lowCount üzerinde dönerdi → O(n · lowCount)
// Yeni kod sadece [k0-W, k0+W] penceresine bakar → O(n · 2·SINC_WINDOW)
// SINC_WINDOW=32 iken, örneğin lowCount=50000 için ~780x hızlanma.
// =============================================================================

void reconstruct(const double *lowSamples, uint32_t lowCount,
                 double *reconstructed, uint32_t reconCount, int step) {
    buildSincLUT();

    for (uint32_t n = 0; n < reconCount; n++) {
        double t   = (double)n / (double)step;
        int    k0  = (int)t;

        int kMin = k0 - SINC_WINDOW + 1; if (kMin < 0)              kMin = 0;
        int kMax = k0 + SINC_WINDOW;     if (kMax >= (int)lowCount) kMax = (int)lowCount - 1;

        double sum = 0.0;
        for (int k = kMin; k <= kMax; k++)
            sum += lowSamples[k] * sincLUT(t - k);

        reconstructed[n] = sum;
    }
}

// =============================================================================
// WAV KAYDETME
// =============================================================================

void saveReconstructedWAV(const char *filename, const int16_t *samples,
                           uint32_t sampleCount, const WAV_HEADER *orig) {
    FILE *f = fopen(filename, "wb");
    if (!f) { fprintf(stderr, "Error: Cannot create %s\n", filename); return; }

    uint16_t numCh      = 1;
    uint16_t bps        = orig->bitsPerSample;
    uint32_t sr         = orig->sampleRate;
    uint32_t dataSize   = sampleCount * sizeof(int16_t);
    uint32_t byteRate   = sr * numCh * (bps / 8);
    uint16_t blockAlign = numCh * (bps / 8);
    uint32_t chunkSize  = 36 + dataSize;
    uint32_t fmtSize    = 16;   // FIX: sabit 16, orig->subchunkSize değil
    uint16_t audioFmt   = 1;

    fwrite("RIFF",       4, 1, f);
    fwrite(&chunkSize,   4, 1, f);
    fwrite("WAVE",       4, 1, f);
    fwrite("fmt ",       4, 1, f);
    fwrite(&fmtSize,     4, 1, f);
    fwrite(&audioFmt,    2, 1, f);
    fwrite(&numCh,       2, 1, f);
    fwrite(&sr,          4, 1, f);
    fwrite(&byteRate,    4, 1, f);
    fwrite(&blockAlign,  2, 1, f);
    fwrite(&bps,         2, 1, f);
    fwrite("data",       4, 1, f);
    fwrite(&dataSize,    4, 1, f);
    fwrite(samples, sizeof(int16_t), sampleCount, f);
    fclose(f);
}

// =============================================================================
// BİLGİ ve OYNATMA
// =============================================================================

void printWAVInfo(const WAV_HEADER *h) {
    printf("\n==============================================\n");
    printf("WAV FILE INFORMATION\n");
    printf("==============================================\n");
    printf("Audio Format:       %u %s\n", h->audioFormat, h->audioFormat == 1 ? "(PCM)" : "(Non-PCM)");
    printf("Number of Channels: %u %s\n", h->numChannels,
           h->numChannels == 1 ? "(Mono)" : h->numChannels == 2 ? "(Stereo)" : "");
    printf("Sample Rate:        %u Hz\n",       h->sampleRate);
    printf("Byte Rate:          %u bytes/sec\n", h->byteRate);
    printf("Block Align:        %u bytes\n",     h->bytePerBlock);
    printf("Bits Per Sample:    %u bits\n",      h->bitsPerSample);
    printf("Data Size:          %u bytes\n",     h->dataSize);
    if (h->byteRate > 0)
        printf("Duration:           %.2f seconds\n", (float)h->dataSize / h->byteRate);
    else
        printf("Duration:           N/A (byteRate is 0)\n");
    printf("==============================================\n");
}

void playWAVFile(const char *filename) {
#ifdef _WIN32
    if (!PlaySoundA(filename, NULL, SND_FILENAME | SND_SYNC))
        fprintf(stderr, "Error: Failed to play audio file\n");
#else
    printf("Audio playback is only supported on Windows\n");
#endif
}

// =============================================================================
// HTML VIEWER
// =============================================================================

void generateHTMLViewer(const char *htmlFile, int numSteps, const char *originalWav) {
    FILE *f = fopen(htmlFile, "w");
    if (!f) { fprintf(stderr, "Error: Cannot create HTML file\n"); return; }

    int factors[] = {16, 8, 4, 2};

    fprintf(f,
        "<!DOCTYPE html><html><head><meta charset='utf-8'>"
        "<title>Signal Reconstruction Viewer</title><style>"
        "body{font-family:Arial;background:#1e1e1e;color:#fff;padding:20px;}"
        "h1{text-align:center;color:#4CAF50;}"
        "h2{color:#2196F3;border-bottom:2px solid #2196F3;padding-bottom:5px;}"
        ".container{max-width:1400px;margin:0 auto;}"
        ".step{background:#2d2d2d;margin:20px 0;padding:20px;border-radius:10px;}"
        ".images{display:flex;gap:20px;flex-wrap:wrap;}"
        ".image-box{flex:1;min-width:500px;}"
        ".image-box h3{color:#FFC107;margin-top:0;}"
        "img{width:100%%;border:2px solid #555;border-radius:5px;}"
        ".info{background:#1a1a1a;padding:10px;margin:10px 0;border-left:4px solid #4CAF50;}"
        "audio{width:100%%;height:40px;}"
        ".comparison{display:flex;gap:20px;margin:20px 0;}"
        ".comparison-box{flex:1;background:#1a1a1a;padding:15px;border-radius:5px;}"
        "button{background:#4CAF50;color:white;border:none;padding:10px 20px;"
        "border-radius:5px;cursor:pointer;font-size:16px;margin:5px;}"
        "button:hover{background:#45a049;}"
        ".play-all{text-align:center;margin:20px 0;}"
        "</style></head><body><div class='container'>"
        "<h1>Signal Reconstruction Viewer</h1>"
        "<div class='play-all'>"
        "<button onclick='playSequentially()'>Play All Sequentially</button>"
        "</div>"
        "<div class='step'><h2>Original Signal</h2>"
        "<img src='1_original.png'>"
        "<div style='padding:15px;background:#1a1a1a;border-radius:5px;margin-top:10px'>"
        "<audio id='original' controls><source src='%s' type='audio/wav'></audio>"
        "</div></div>\n", originalWav);

    for (int i = 0; i < numSteps; i++) {
        int fac = factors[i];
        fprintf(f,
            "<div class='step'>"
            "<h2>Reconstruction: Factor %d (1/%d samples kept)</h2>"
            "<div class='comparison'>"
            "<div class='comparison-box'><b>Original</b><br>"
            "<audio controls><source src='%s' type='audio/wav'></audio></div>"
            "<div class='comparison-box'><b>Reconstructed (Factor %d)</b><br>"
            "<audio id='recon%d' controls>"
            "<source src='temp_recon_factor_%d.wav' type='audio/wav'></audio></div>"
            "</div>"
            "<div class='images'>"
            "<div class='image-box'><h3>Original</h3><img src='1_original.png'></div>"
            "<div class='image-box'><h3>Reconstructed</h3>"
            "<img src='2_recon_factor_%d.png'></div>"
            "</div></div>\n",
            fac, fac, originalWav, fac, fac, fac, fac);
    }

    fprintf(f,
        "<script>\n"
        "let ci=0;\n"
        "const ids=['original','recon16','recon8','recon4','recon2'];\n"
        "function playSequentially(){ci=0;playNext();}\n"
        "function playNext(){\n"
        "  if(ci>=ids.length){alert('Done!');return;}\n"
        "  const a=document.getElementById(ids[ci]);\n"
        "  a.currentTime=0;a.play();\n"
        "  a.onended=function(){ci++;setTimeout(playNext,1000);};\n"
        "}\n"
        "</script>\n"
        "</div></body></html>\n");

    fclose(f);
    printf("✓ HTML viewer generated: %s\n", htmlFile);
}

// =============================================================================
// MAIN
// =============================================================================

int main(int argc, char *argv[]) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <input_wav_file>\n", argv[0]);
        return EXIT_FAILURE;
    }

    buildSincLUT(); // LUT'u bir kez hazırla

    WAV_HEADER header;
    long       dataOffset = 0;

    if (!readWAVHeader(argv[1], &header, &dataOffset))
        return EXIT_FAILURE;

    printWAVInfo(&header);

    uint8_t *data = readWAVData(argv[1], dataOffset, header.dataSize);
    if (!data) return EXIT_FAILURE;

    int16_t  *samples      = (int16_t *)data;
    uint32_t  totalSamples = header.dataSize / header.bytePerBlock;

    printf("\nTotal samples per channel: %u (~%.2f seconds)\n",
           totalSamples, (float)totalSamples / header.sampleRate);

    // İlk kanalı çıkar — tüm dosya
    int16_t *ch = malloc(totalSamples * sizeof(int16_t));
    if (!ch) { fprintf(stderr, "malloc failed\n"); free(data); return EXIT_FAILURE; }
    for (uint32_t i = 0; i < totalSamples; i++)
        ch[i] = samples[i * header.numChannels];

    printf("Plotting original signal...\n");
    plotSignalToPNG("1_original.png", ch, totalSamples);

    int factors[]  = {16, 8, 4, 2};
    int numFactors = 4;

    for (int idx = 0; idx < numFactors; idx++) {
        int factor = factors[idx];
        printf("Processing factor %2d... ", factor); fflush(stdout);

        uint32_t maxDown = totalSamples / factor + 2;
        double  *down    = malloc(maxDown       * sizeof(double));
        double  *recon   = malloc(totalSamples  * sizeof(double));
        int16_t *reconI  = malloc(totalSamples  * sizeof(int16_t));

        if (!down || !recon || !reconI) {
            fprintf(stderr, "malloc failed for factor %d\n", factor);
            free(down); free(recon); free(reconI); continue;
        }

        uint32_t downCount = 0;
        downSample(ch, totalSamples, factor, down, &downCount);
        reconstruct(down, downCount, recon, totalSamples, factor);

        for (uint32_t i = 0; i < totalSamples; i++) {
            double v = recon[i];
            reconI[i] = v >  32767.0 ?  32767 :
                        v < -32768.0 ? -32768 : (int16_t)v;
        }

        char pngFile[64], wavFile[64];
        sprintf(pngFile, "2_recon_factor_%d.png", factor);
        sprintf(wavFile, "temp_recon_factor_%d.wav", factor);

        plotSignalToPNG(pngFile, reconI, totalSamples);
        saveReconstructedWAV(wavFile, reconI, totalSamples, &header);

        printf("✓\n");
        free(down); free(recon); free(reconI);
    }

    generateHTMLViewer("signal_viewer.html", numFactors, argv[1]);

#ifdef _WIN32
    system("start signal_viewer.html");
#endif

    printf("\nPress ENTER to start audio playback demo...\n");
    getchar();

    for (int idx = 0; idx < numFactors; idx++) {
        int factor = factors[idx];
        char wavFile[64];
        sprintf(wavFile, "temp_recon_factor_%d.wav", factor);
        printf("▶ Factor %d (1/%d samples)...\n", factor, factor);
        playWAVFile(wavFile);
        printf("  ✓\n\n");
#ifdef _WIN32
        if (idx < numFactors - 1) Sleep(2000);
#endif
    }

    printf("▶ Original...\n");
    playWAVFile(argv[1]);
    printf("\n✓ Demo completed! Check signal_viewer.html\n");

    free(ch);
    free(data);
    return EXIT_SUCCESS;
}