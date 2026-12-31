// A stand-in AppImage for test_install_appimage.sh: an ELF (so the type 2 magic can be patched into its padding)
// that hands its own path and arguments to fake_appimage.sh
#include <cstdio>
#include <unistd.h>
#include <vector>

int main(int argc, char **argv)
{
    char self[4096];
    const ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0)
        return 127;
    self[n] = '\0';
    std::vector<char *> args{const_cast<char *>("sh"), const_cast<char *>(FAKE_APPIMAGE_SH), self};
    for (int i = 1; i < argc; ++i)
        args.push_back(argv[i]);
    args.push_back(nullptr);
    execv("/bin/sh", args.data());
    std::perror("execv /bin/sh");
    return 127;
}
