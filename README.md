# gesture-gaussian-effects

Real-time webcam effect: soft glowing blobs that drift over the video, pulse in brightness and are pulled back toward the center of the frame. Written in C++17 with OpenCV.

> **Status:** early prototype. Gesture recognition is not implemented: the blobs move on their own and do not react to hands. The glow is a Gaussian blur, not 3D Gaussian Splatting.

## How It Works
1. `create_blobs` places 15 blobs in the center of the frame with random velocities and evenly spaced hues.
2. `update_blobs` moves them on every frame: applies a pulsating pull toward the center, bounces them off the frame borders and updates their color and brightness.
3. `render_blobs` draws the glow. The blurred disc is computed once per radius and then tinted for each blob.
4. `main` blends the result with the webcam image.

## Project Structure
```
.
├── src/
│   ├── main.cpp          # Webcam loop and display
│   ├── MagicBlob.hpp     # Blob structure, main constants
│   └── MagicBlob.cpp     # Physics, colors and rendering
├── tests/
│   ├── test_gaussian.cpp # Blob physics, colors and rendering
│   └── test_opencv.cpp   # Basic OpenCV checks
├── CMakeLists.txt        # Build configuration
└── Dockerfile            # Ubuntu 22.04 build environment
```

Not used by the current build: `3rdparty/` (OpenPose and Caffe submodules), `include/config.h.in`, `imgs/` and `download_models.sh` (its model links return 404).

## Installation & Usage

### Requirements
- Linux (Ubuntu 22.04 recommended)
- CMake 3.15+, a C++17 compiler and OpenCV
- GoogleTest (not needed with `-DBUILD_TESTING=OFF`)
- Webcam

### Docker Deployment (Recommended)
```bash
git clone https://github.com/xmarva/gesture-gaussian-effects.git
cd gesture-gaussian-effects

# Build image
docker build -t magic-splats .

# Run with webcam
docker run -it --rm \
  --device /dev/video0:/dev/video0 \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  -e DISPLAY=$DISPLAY \
  magic-splats
```

### Manual Build
```bash
# Dependencies
sudo apt install build-essential cmake libopencv-dev libgtest-dev

# Build
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)

# Launch (Esc to quit)
./MagicSplats
```

## Configuration
There is no config file and there are no command-line options. Change the constants in the source and rebuild:

| Constant | File | Meaning |
|---|---|---|
| `WIDTH`, `HEIGHT` | `src/MagicBlob.hpp` | Requested camera resolution and the area blobs move in |
| `BLOBS_COUNT` | `src/MagicBlob.hpp` | Number of blobs |
| `MAX_SPEED` | `src/MagicBlob.hpp` | Maximum initial speed per axis, pixels per frame |
| `COLOR_SPEED` | `src/MagicBlob.cpp` | Hue change, degrees per frame |
| `GROUP_FORCE` | `src/MagicBlob.cpp` | Strength of the pull toward the center |
| `SPREAD_INTERVAL` | `src/MagicBlob.cpp` | Period of the pull pulsation, seconds of animation time |
| `GLOW_SIGMA` | `src/MagicBlob.cpp` | Glow softness (blur sigma, pixels) |

The camera index (`0`) is set in `src/main.cpp`.

## Testing Suite
```bash
# Run all validation tests
cd build
ctest -V

# Check blob physics, colors and rendering
./MagicSplats_test --gtest_filter='BlobTests.*'

# Check OpenCV integration
./MagicSplats_test --gtest_filter='OpenCVTest.*'
```
