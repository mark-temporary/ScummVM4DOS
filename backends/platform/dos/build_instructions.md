Ensure you have the [DJGPP compiler toolchain](https://github.com/andrewwutw/build-djgpp/releases) for your OS installed and run the `setenv` script from therein.

Extract [DJGPP-Allegro](https://github.com/mark-temporary/ScummVM4DOS/releases/download/djgpp-allegro/DJGPP.zip) somewhere.

From within the root of your local copy of this repository, run

```
./configure --with-allegro-prefix=PATH/TO/DJGPP-Allegro/DJGPP/ALLEGRO/ --host=i486-pc-msdosdjgpp
```

Then run `make`

After a while, `scummvm.exe` should be built.

Notes:

- If `--host=i486-pc-msdosdjgpp` doesn't work, your system's toolchain might ship `--host=i586-pc-msdosdjgpp` instead.
  - Note that this isn't the target architecture.
    You can build for e. g. i386 by adding `march=i386` to CFLAGS/CXXFLAGS.

- You can use something like `--disable-all-engines --enable-engine=scumm,agi` to enable only a select number of engines.
  Only SCUMM and AGI have been tested.
