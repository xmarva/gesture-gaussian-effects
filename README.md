# gesture-gaussian-effects

Real-time hand gestures that control glowing blobs and sparks on top of webcam video. Written in C++17 with OpenCV; hands are tracked with the MediaPipe Hands models.

> **Status:** early prototype. The glow is a Gaussian blur, not 3D Gaussian Splatting.

## Gestures

| Gesture | Pose | Effect |
|---|---|---|
| Point | Index finger up | Trail of sparks behind the fingertip |
| Victory | Index and middle fingers up | Spark fountains from both fingertips |
| Palm | Four fingers straight | Flash, blobs fly away from the hand |
| Fist | All fingers curled, thumb tucked | Blobs swirl around the fist |
| Pinch | Thumb and index finger touch | Nearest blob flies to the fingers; open them to throw it |
| Ok | Pinch with the other three fingers straight | Blobs form a rotating ring |
| Rock | Index finger and pinky up | Blobs pulse and cycle through colors |

Up to two hands are tracked at once. Without a gesture the blobs drift and are pulled back toward the center of the frame.

## How It Works
1. `HandTracker` finds a palm and then 21 points of the hand. While the hand stays in view, the search area comes from the previous frame, so the palm detector runs only for new hands.
2. `classify_gesture` compares finger bends and distances relative to the palm size, so rotation and scale do not matter. `GestureFilter` switches the gesture only after 3 identical frames.
3. `HandEffects` applies the gesture to blobs and sparks and draws the glow.
4. `main` blends the result with the video.

## Project Structure
```
.
├── src/
│   ├── main.cpp          # Video loop and command-line options
│   ├── Hand.hpp          # Hand points and gesture list
│   ├── HandTracker.*     # Palm detection and hand points
│   ├── Gesture.*         # Gesture recognition
│   ├── HandEffects.*     # What each gesture does
│   └── MagicBlob.*       # Blob physics, colors and glow
├── include/config.h.in   # Path to the models, filled in by CMake
├── tests/                # GoogleTest suite
├── imgs/gestures.gif     # Recorded hand, used by the tests
├── download_models.sh    # Fetches the hand models (8 MB)
├── CMakeLists.txt        # Build configuration
└── Dockerfile            # Ubuntu 26.04 build environment
```

The `3rdparty/` submodules (OpenPose and Caffe) are not used by the current build.

## Installation & Usage

### Requirements
- Linux or macOS, CMake 3.15+ and a C++17 compiler
- OpenCV 4.10+. The packages in Ubuntu 22.04 and 24.04 are older and cannot load the hand model: use Ubuntu 26.04, Docker or your own OpenCV build
- GoogleTest (not needed with `-DBUILD_TESTING=OFF`)
- Webcam or a video file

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

# Process a video file
docker run --rm -v "$PWD:/data" magic-splats \
  --video /data/input.mp4 --output /data/output.mp4
```

### Manual Build
```bash
# Dependencies: Ubuntu 26.04
sudo apt install build-essential cmake curl libopencv-dev libgtest-dev
# or macOS
brew install cmake opencv googletest

# Hand models
./download_models.sh

# Build
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . -j4

# Launch
./MagicSplats
```

### Options

| Option | Meaning |
|---|---|
| `--video FILE` | Read a video file instead of the webcam |
| `--output FILE` | Write the result to a video file instead of showing it |
| `--debug` | Draw hand points and gesture names |

Keys: `Esc` quits, `D` toggles the debug view.

## Configuration
There is no config file. Change the constants in the source and rebuild:

| Constant | File | Meaning |
|---|---|---|
| `WIDTH`, `HEIGHT` | `src/MagicBlob.hpp` | Requested camera resolution |
| `BLOBS_COUNT` | `src/MagicBlob.hpp` | Number of blobs |
| `MAX_SPEED` | `src/MagicBlob.hpp` | Maximum initial speed per axis, pixels per frame |
| `BLOB_RADIUS` | `src/MagicBlob.hpp` | Blob radius, pixels |
| `COLOR_SPEED` | `src/MagicBlob.cpp` | Hue change, degrees per frame |
| `GROUP_FORCE` | `src/MagicBlob.cpp` | Strength of the pull toward the center |
| `SPREAD_INTERVAL` | `src/MagicBlob.cpp` | Period of the pull pulsation, seconds of animation time |
| `GLOW_SIGMA` | `src/MagicBlob.cpp` | Glow softness (blur sigma, pixels) |
| `STRAIGHT_COS`, `CURLED_COS` | `src/Gesture.cpp` | How straight or bent a finger must be |
| `TOUCH_DISTANCE` | `src/Gesture.cpp` | Pinch sensitivity, share of the palm size |
| `MAX_SPARKS`, `SPARK_LIFETIME` | `src/HandEffects.cpp` | Number and lifetime of sparks |

The camera index (`0`) is set in `src/main.cpp`.

## Testing Suite
```bash
# Run all validation tests
cd build
ctest -V

# Check blob physics, colors and rendering
./MagicSplats_test --gtest_filter='BlobTests.*'

# Check gestures and effects
./MagicSplats_test --gtest_filter='GestureTests.*:EffectTests.*'

# Check tracking on a recorded hand (needs the models)
./MagicSplats_test --gtest_filter='TrackerTests.*'

# Check OpenCV integration
./MagicSplats_test --gtest_filter='OpenCVTest.*'
```

## Models
The palm detection and hand landmark models come from [OpenCV Zoo](https://github.com/opencv/opencv_zoo) (Apache 2.0). They are converted from [MediaPipe Hands](https://github.com/google-ai-edge/mediapipe) and are downloaded by `download_models.sh` with checksum verification.
