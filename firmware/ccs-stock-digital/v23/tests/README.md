Offline comparison on Apple Silicon macOS. From this tests directory run the commands below. No Arduino or USB access is needed. Nano-R4-code-flash.bin is a test fixture including the bootloader. Do not upload it as a sketch.

```sh
python3 -m pip install --target deps unicorn==2.1.4
clang++ -std=c++14 -shared -fPIC mock.cpp -o mock.dylib
python3 test.py
python3 test.py fault
```

Use an environment that allows the emulator to map executable memory. Keep Python assertions enabled. Expected counts are 32477 and 620.
