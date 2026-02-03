# 🖼️ Terminal BMP Image Editor (C)

A command-line based bitmap (BMP) image editor written in C, featuring a layered rendering system, interactive command interface, and full binary BMP parsing and serialization.

This project was developed as part of a university systems programming assignment (Introduction to Structured Programming, TU Graz) and demonstrates low-level file I/O, binary format handling, memory management, and modular program architecture in C.

---

## ✨ Features

- 📂 **Load BMP images**
- 🧱 **Layer-based composition**
  - Stack multiple images in layers
  - Switch active layer
  - Undo layer placement
  - Visualize layer tree
- ✂️ **Crop BMP images**
- 🖨️ **Render and print canvas in terminal**
  - Truecolor ANSI output
  - Pixel-accurate preview
- 💾 **Save composed image to BMP**
- 🧠 **Interactive command parser**
- 🛡️ **Robust error handling and memory safety**
- 🔁 **Undo functionality**
- 📚 **BMP library management**

---

## 🧩 Architecture Overview

The project is structured around a central application context that tracks all global program state:

- Canvas dimensions
- Loaded BMP image library
- Layer tree
- Active layer
- Error state
- Command table
- Runtime flags

This allows clean function interfaces and avoids excessive global variables or long parameter lists.

### Core Components

- **BMP Parser & Writer**
  - Binary parsing of BMP headers
  - Little-endian handling
  - Packed structs for exact layout
  - Row padding handling
- **Layer System**
  - Tree-based layer structure
  - Parent/child relationships
  - Render chain resolution
- **Renderer**
  - Alpha-aware pixel composition
  - Terminal truecolor rendering
- **Command Dispatcher**
  - Enum-based command mapping
  - Tokenized input parsing

---

## 📸 Supported BMP Format

- 24-bit BMP (BGR)
- 32-bit BMP (BGRA)
- Bottom-up and top-down BMPs
- Proper handling of:
  - Row padding
  - Little-endian fields
  - Packed headers

---

## 🛠️ Build Instructions

### Requirements

- GCC or Clang
- POSIX-compatible system (Linux/macOS)
- ANSI-compatible terminal for truecolor output

### Compile:

```bash
gcc -Wall -Wextra -Wpedantic -std=c11 -O2 *.c -o bmp_editor
```

### Run: 
```bash
./bmp_editor <CANVAS_X_SIZE> <CANVAS_Y_SIZE>
```
