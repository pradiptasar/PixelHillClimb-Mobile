# Pixel Hill Climb — Mobile Edition (Android & iOS)

This is the mobile-ready Qt C++ version of **Pixel Hill Climb**, preserving the complete `physics.cpp` / `physics.h` engine and pixel-art renderer while adding multi-touch controls, fullscreen landscape support, and mobile lifecycle handling.

## Mobile Features Added
- **Multi-Touch Controls (`QTouchEvent`)**: Hold `GAS` + `NITRO` + `FIRE` simultaneously with multiple fingers.
- **Ergonomic Landscape Layout**:
  - **Bottom-Left**: `BRAKE` pedal, plus `DOWN` (appears while flying to descend/land).
  - **Bottom-Right**: `GAS` pedal, `NITRO` (becomes `UP` while flying), `FIRE`, and `FLY` / `LAND` toggle.
  - **Top-Center**: `||` (Pause/Play), `DAY` (Day/Night toggle), and `RST` (Quick Restart).
- **Tap-to-Start / Resume / Restart**: Tap anywhere on the Title, Paused, or Game Over screens (with a short post-crash grace delay).
- **Responsive Full-Screen Scaling**: Aspect-ratio-preserving nearest-neighbor scaling fills modern phone screens while keeping crisp pixel art.
- **Background Auto-Pause**: Automatically pauses gameplay and saves your best distance when switching apps or locking the screen.
- **Android & iOS Configs**: Includes `android/AndroidManifest.xml` (landscape fullscreen) and `ios/Info.plist`, plus both `PixelHillClimb.pro` (qmake) and `CMakeLists.txt` (Qt 5 / Qt 6).

## How to Build & Deploy
1. Open `PixelHillClimb.pro` (qmake) or `CMakeLists.txt` (CMake) in **Qt Creator**.
2. Select an **Android** (Clang arm64-v8a) or **iOS** kit.
3. Connect your device (with USB Debugging enabled for Android) and click **Run** to build and install the app.
