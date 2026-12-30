ccuser(){ clang --target=aarch64-w64-windows-gnu -isystem /usr/x86_64-w64-mingw32/include -D_WIN32_WINNT=0x0A00 -DWIN32_LEAN_AND_MEAN -Wall -Wextra -Oz -fno-builtin -c "$@"; }
