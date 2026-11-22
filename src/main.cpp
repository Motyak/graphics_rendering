#include <cstdio>
#include <cstdint>
#include <vector>
#include <cmath>
#include <algorithm>
#include <csignal>

#include <testt.h>
#include <testt2.h>

#ifdef _WIN32
    #define POPEN _popen
    #define PCLOSE _pclose
    #define PIPE_WRITE_MODE "wb"
#else
    #define POPEN popen
    #define PCLOSE pclose
    #define PIPE_WRITE_MODE "w"
#endif

const int WIDTH = 1920;
const int HEIGHT = 1080;
const int FPS = 60;
const int TOTAL_FRAMES = FPS * 10;

int main() {
    #ifndef _WIN32
    // Évite le crash silencieux SIGPIPE sous Linux/macOS si ffmpeg ferme le pipe
    std::signal(SIGPIPE, SIG_IGN);
    #endif

    FILE* ffmpeg = POPEN(
        "ffmpeg -y -f rawvideo -vcodec rawvideo -pix_fmt rgba "
        "-s 1920x1080 -r 60 -i - -c:v libx264 -pix_fmt yuv420p -preset fast output.mp4",
        PIPE_WRITE_MODE
    );

    if (!ffmpeg) {
        std::perror("Erreur : impossible de lancer ffmpeg");
        return 1;
    }

    std::vector<uint32_t> frame(WIDTH * HEIGHT);

    for (int f = 0; f < TOTAL_FRAMES; ++f) {
        float time = (float)f / FPS;
        std::fill(frame.begin(), frame.end(), 0xFF140A05);

        for (int s = 0; s < 500; ++s) {
            int x = (s * 7919) % WIDTH;
            int y = (s * 6271) % HEIGHT;
            float blink = 0.5f + 0.5f * std::sin(time * 4.0f + s);
            uint8_t b = (uint8_t)(blink * 255);
            frame[y * WIDTH + x] = (0xFF << 24) | (b << 16) | (b << 8) | b;
        }

        size_t written = std::fwrite(frame.data(), sizeof(uint32_t), WIDTH * HEIGHT, ffmpeg);
        if (written < (size_t)(WIDTH * HEIGHT)) {
            std::fprintf(stderr, "FFmpeg a interrompu l'ecriture a la frame %d\n", f);
            break;
        }
    }

    PCLOSE(ffmpeg);
    return 0;
}

