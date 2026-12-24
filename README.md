# gesture-gaussian-effects

Real-time hand gestures that cast glowing effects on top of webcam video: lightning, fire, magic circles, fireworks. Written in C++17 with OpenCV; hands are tracked with the MediaPipe Hands models.

<p align="center">
  <img src="imgs/demo/demo.webp" width="800" alt="Seven hand gestures, each with its own glowing effect">
</p>

## Gestures

| Gesture | Pose | Effect | |
|---|---|---|---|
| Point | Index finger up | **Light ribbons.** Three comets weave neon ribbons around the fingertip; move the hand to stretch them | <img src="imgs/demo/point.webp" width="200" alt="Point effect"> |
| Victory | Index and middle fingers up | **Lightning.** Electric arcs jump between the two fingertips and strike outwards | <img src="imgs/demo/victory.webp" width="200" alt="Victory effect"> |
| Palm | Four fingers straight | **Magic circle.** A golden circle of runes unfolds in front of the palm, spins and sways | <img src="imgs/demo/palm.webp" width="200" alt="Palm effect"> |
| Fist | All fingers curled, thumb tucked | **Fire.** The fist burns, embers fly up | <img src="imgs/demo/fist.webp" width="200" alt="Fist effect"> |
| Pinch | Thumb and index finger touch | **Star.** An emerald star is born between the fingers; open them to throw it, and it bursts | <img src="imgs/demo/pinch.webp" width="200" alt="Pinch effect"> |
| Ok | Pinch with the other three fingers straight | **Soap bubbles.** Iridescent bubbles float out of the ring of fingers and pop | <img src="imgs/demo/ok.webp" width="200" alt="Ok effect"> |
| Rock | Index finger and pinky up | **Fireworks.** Rockets launch from both fingertips and burst in different colors | <img src="imgs/demo/rock.webp" width="200" alt="Rock effect"> |

Up to two hands are tracked at once, each with its own effect. The scene dims while an effect is running. Without a gesture, soft glowing blobs drift over the video.

## How It Works
1. `HandTracker` finds a palm and then 21 points of the hand. While the hand stays in view, the search area comes from the previous frame, so the palm detector runs only for new hands.
2. `classify_gesture` compares finger bends and distances relative to the palm size, so rotation and scale do not matter. `GestureFilter` switches the gesture only after 3 identical frames.
3. `HandEffects` starts an effect for every hand and gesture and lets the old one burn out when the gesture changes. The effects themselves are in `GestureEffect.cpp`.
4. `GlowCanvas` collects the light. Lines and sparks go to a sharp layer; glow, fire and halos are 2D Gaussian splats added up in a quarter-resolution floating-point layer. The sum saturates smoothly, like film, and is added to the video.

## Project Structure
```
.
├── src/
│   ├── main.cpp          # Video loop and command-line options
│   ├── Hand.hpp          # Hand points and gesture list
│   ├── HandTracker.*     # Palm detection and hand points
│   ├── Gesture.*         # Gesture recognition
│   ├── HandEffects.*     # Starts, stops and draws the effects
│   ├── GestureEffect.*   # The seven effects
│   ├── GlowCanvas.*      # Gaussian splats, glowing lines, blending
│   └── MagicBlob.*       # Background blobs
├── include/config.h.in   # Path to the models, filled in by CMake
├── tests/                # GoogleTest suite
├── imgs/gestures.gif     # Recorded hand, used by the tests
├── imgs/demo/            # Demo for this page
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
| `--output FILE` | Write the result to a video file. With the webcam the window stays open and `Esc` ends the recording |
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
| `STRAIGHT_COS`, `CURLED_COS` | `src/Gesture.cpp` | How straight or bent a finger must be |
| `TOUCH_DISTANCE` | `src/Gesture.cpp` | Pinch sensitivity, share of the palm size |
| `IDLE_BRIGHTNESS`, `SHOW_BRIGHTNESS` | `src/HandEffects.cpp` | Video brightness without an effect and during one |
| `EXPOSURE` | `src/GlowCanvas.cpp` | Glow strength: the lower the value, the faster light turns white |

The camera index (`0`) is set in `src/main.cpp`.

## Testing Suite
```bash
# Run all validation tests
cd build
ctest -V

# Check blob physics, colors and light rendering
./MagicSplats_test --gtest_filter='BlobTests.*:CanvasTests.*'

# Check gestures and effects
./MagicSplats_test --gtest_filter='GestureTests.*:EffectTests.*'

# Check tracking on a recorded hand (needs the models)
./MagicSplats_test --gtest_filter='TrackerTests.*'

# Check OpenCV integration
./MagicSplats_test --gtest_filter='OpenCVTest.*'
```

## Models
The palm detection and hand landmark models come from [OpenCV Zoo](https://github.com/opencv/opencv_zoo) (Apache 2.0). They are converted from [MediaPipe Hands](https://github.com/google-ai-edge/mediapipe) and are downloaded by `download_models.sh` with checksum verification.
