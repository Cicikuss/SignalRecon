# 🎵 WAV Signal Analyzer & Reconstruction Demo

Interactive signal processing demonstration tool that visualizes and compares original vs reconstructed audio signals using different downsampling factors.

## 📋 Features

### 🎧 Audio Processing
- **WAV File Analysis**: Reads and parses WAV file headers with support for various formats
- **Multi-Channel Support**: Handles mono and stereo audio files
- **Audio Playback**: Real-time audio playback on Windows using WinMM

### 📊 Signal Visualization
- **PNG Plot Generation**: Creates high-quality signal plots using pbPlots library
- **Side-by-Side Comparison**: Visual comparison of original vs reconstructed signals
- **Interactive HTML GUI**: Browser-based viewer with embedded audio players

### 🔄 Signal Reconstruction
- **Progressive Downsampling**: Demonstrates signal quality at different sampling rates
- **Sinc Interpolation**: Uses sinc function for signal reconstruction
- **Multiple Quality Levels**: 4 different downsampling factors (16x, 8x, 4x, 2x)

### 🌐 Web Interface
- **Modern Dark Theme**: Eye-friendly dark interface
- **Interactive Audio Players**: Play and compare audio directly in browser
- **Auto-Play Feature**: Sequential playback of all reconstructions
- **Responsive Design**: Works on different screen sizes

---

## 🚀 Quick Start

### Prerequisites
- **Windows OS** (for audio playback)
- **MinGW-w64 GCC** compiler
- **Audio file**: Any standard WAV file (PCM format recommended)

### Compilation
```bash
gcc main.c plotter.c pbPlots.c supportLib.c -o main -lm -lwinmm
```

### Usage
```bash
.\main.exe .\audio.wav
```

---

## 📖 How It Works

### 1. **WAV File Reading**
The program reads and parses WAV file structure:
- RIFF header
- fmt chunk (audio format, channels, sample rate, etc.)
- data chunk (actual audio samples)

### 2. **Signal Processing Pipeline**
```
Original Signal
    ↓
Downsample (Factor: 16, 8, 4, 2)
    ↓
Reconstruct using Sinc Interpolation
    ↓
Generate Plots & Audio Files
    ↓
Create HTML Viewer
```

### 3. **Reconstruction Algorithm**
Uses **sinc interpolation** for signal reconstruction:
```
sinc(x) = sin(πx) / (πx)
```
Each reconstructed sample is computed by convolving downsampled data with sinc function.

### 4. **Progressive Demo**
The program demonstrates how signal quality improves with higher sampling rates:
- **Factor 16**: Very low quality (robot-like sound)
- **Factor 8**: Low quality (noticeable distortion)
- **Factor 4**: Medium quality (acceptable clarity)
- **Factor 2**: High quality (close to original)

---

## 📁 Project Structure

```
signal&systems/
├── main.c              # Main program & WAV handling
├── plotter.c           # PNG plotting module
├── plotter.h           # Plotter header
├── pbPlots.c           # Plotting library
├── pbPlots.h           # Plotting library header
├── supportLib.c        # Support functions
├── supportLib.h        # Support library header
├── audio.wav           # Input audio file (user provided)
├── README.md           # This file
└── [Generated files]
    ├── signal_viewer.html          # Interactive viewer
    ├── 1_original.png              # Original signal plot
    ├── 2_recon_factor_16.png       # Reconstructed (16x)
    ├── 2_recon_factor_8.png        # Reconstructed (8x)
    ├── 2_recon_factor_4.png        # Reconstructed (4x)
    ├── 2_recon_factor_2.png        # Reconstructed (2x)
    ├── temp_recon_factor_16.wav    # Reconstructed audio (16x)
    ├── temp_recon_factor_8.wav     # Reconstructed audio (8x)
    ├── temp_recon_factor_4.wav     # Reconstructed audio (4x)
    └── temp_recon_factor_2.wav     # Reconstructed audio (2x)
```

---

## 🎬 Program Flow

1. **Parse Command Line**: Reads input WAV filename
2. **Read WAV File**: Extracts header and audio data
3. **Display Info**: Shows sample rate, channels, bit depth, etc.
4. **Generate Plots**: Creates PNG images for all reconstructions
5. **Create HTML Viewer**: Generates interactive web interface
6. **Launch Browser**: Opens HTML viewer automatically
7. **Audio Demo** (Optional): Sequential playback with pauses
8. **Play Original**: Finally plays original audio for comparison

---

## 🖥️ HTML Viewer Features

### Audio Comparison
Each reconstruction level shows:
- 🎯 **Original Audio Player**: Reference sound
- 🔄 **Reconstructed Audio Player**: Processed sound
- 📊 **Side-by-Side Plots**: Visual comparison

### Controls
- **▶️ Play All Sequentially**: Auto-play all reconstructions with 1-second pauses
- **Individual Players**: Manual control over each audio segment
- **Standard HTML5 Controls**: Play, pause, seek, volume

### Visual Design
- Dark theme for comfortable viewing
- Color-coded sections
- Emoji indicators for better UX
- Responsive layout

---

## ⚙️ Configuration

### Adjust Sample Duration
In `main.c`, line ~510:
```c
uint32_t samplesToPlot = (totalSamples > 240000) ? 240000 : totalSamples;
```
- Current: 240,000 samples (~5 seconds at 48kHz)
- Modify to change audio duration

### Downsampling Factors
In `main.c`, line ~524:
```c
int factors[] = {16, 8, 4, 2};
```
- Add or remove factors as needed
- Lower values = better quality

### Plot Resolution
In `plotter.c`:
```c
DrawScatterPlot(canvasReference, 1200, 600, ...);
```
- Width: 1200px
- Height: 600px

---

## 📚 Technical Details

### WAV File Format Support
- **Audio Format**: PCM (type 1)
- **Sample Rates**: Any (tested with 44.1kHz, 48kHz)
- **Bit Depths**: 16-bit (primary), others supported
- **Channels**: Mono, Stereo (uses first channel for processing)
- **Chunk Support**: Handles LIST, INFO chunks (skips safely)

### Signal Processing
- **Downsampling**: Simple decimation (keeps every N-th sample)
- **Reconstruction**: Sinc interpolation with windowing
- **Data Format**: 16-bit signed PCM
- **Buffer Management**: Dynamic memory allocation

### Platform Dependencies
- **Windows**: Required for audio playback (WinMM API)
- **Cross-platform plotting**: pbPlots library works on Linux/Mac
- **HTML Viewer**: Works in any modern browser

---

## 🐛 Troubleshooting

### Compilation Errors
```bash
# If pbPlots symbols conflict with Windows.h:
# The project already separates them into plotter.c
# Make sure to compile all files together
```

### Audio Issues
- **No sound**: Check volume, ensure WAV is PCM format
- **Distorted sound**: Input file may be corrupted
- **Permission denied**: Close running executables before recompiling

### Memory Issues
- Large files may require adjusting `samplesToPlot` limit
- Ensure sufficient RAM for processing

---

## 🎓 Educational Value

This project demonstrates:
1. **Nyquist-Shannon Sampling Theorem**: Effects of undersampling
2. **Signal Reconstruction**: Practical application of sinc interpolation
3. **Audio Processing**: WAV format, PCM encoding
4. **Data Visualization**: Converting numerical data to visual plots
5. **Interactive Demo**: Combining audio and visual feedback

Perfect for:
- Signal Processing courses
- Digital Communications labs
- Audio Engineering students
- DSP enthusiasts

---

## 📄 License

This project is provided as-is for educational purposes.

### Libraries Used
- **pbPlots**: Plotting library (included)
- **supportLib**: Helper functions (included)
- **WinMM**: Windows Multimedia API (system library)

---

## 🤝 Contributing

Suggestions for improvement:
- [ ] Add FFT spectrum analysis
- [ ] Support for more audio formats (MP3, FLAC)
- [ ] Real-time processing
- [ ] More reconstruction algorithms (linear, cubic)
- [ ] Cross-platform audio playback (PortAudio)

---

## 👨‍💻 Author

Signal reconstruction demonstration tool
Created for Signal Processing & Systems course

---

## 📞 Support

If you encounter issues:
1. Check your WAV file is valid PCM format
2. Ensure MinGW-w64 is properly installed
3. Verify all source files are present
4. Check terminal output for specific error messages

---

**Made with ❤️ for Signal Processing Education**

*Last Updated: March 2, 2026*
