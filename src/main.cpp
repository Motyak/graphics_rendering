#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

// Résolution interne fixe du backbuffer (puissance de 2, style NES/SNES)
static const int BUFFER_W = 256;
static const int BUFFER_H = 256;

// Résolution initiale de la fenêtre
static const int INIT_WIN_W = 900;
static const int INIT_WIN_H = 900;

// Utilitaire pour empaqueter R, G, B, A (0-255) dans un uint32_t (format RGBA little-endian)
static inline uint32_t pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

// Ta fonction de rendu 100% CPU sur pointeur brut
static void render_backbuffer(uint32_t* pixels, int w, int h, float t) {
    for (int y = 0; y < h; ++y) {
        uint32_t* row = pixels + (y * w);
        for (int x = 0; x < w; ++x) {
            // Exemple : motif XOR rétro animé (classique demoscene)
            uint8_t c = (uint8_t)((x ^ y) + (int)(t * 60.0f));
            uint8_t r = c;
            uint8_t g = (uint8_t)(c * 0.5f + 127.0f * sinf(t * 2.0f));
            uint8_t b = (uint8_t)(255 - c);

            row[x] = pack_rgba(r, g, b);
        }
    }
}

int main(void) {
    if (!glfwInit()) {
        fprintf(stderr, "Erreur: impossible d'initialiser GLFW\n");
        return 1;
    }

    // Contexte OpenGL 3.3 Core (nécessaire pour glBlitFramebuffer)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(INIT_WIN_W, INIT_WIN_H, "Backbuffer 256x256 -> 900x900", NULL, NULL);
    if (!window) {
        fprintf(stderr, "Erreur: impossible de creer la fenetre GLFW\n");
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1); // V-Sync activée

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        fprintf(stderr, "Erreur: impossible d'initialiser GLAD\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // Allocation manuelle du backbuffer sur le tas (heap)
    size_t buffer_bytes = (size_t)(BUFFER_W * BUFFER_H) * sizeof(uint32_t);
    uint32_t* backbuffer = (uint32_t*)malloc(buffer_bytes);
    if (!backbuffer) {
        fprintf(stderr, "Erreur: echec malloc backbuffer\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // 1. Création de la texture OpenGL qui recevra les pixels du CPU
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, BUFFER_W, BUFFER_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    // 2. Attachement de la texture à un Framebuffer (FBO) en lecture
    GLuint read_fbo = 0;
    glGenFramebuffers(1, &read_fbo);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, read_fbo);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);

    // 3. Boucle principale
    while (!glfwWindowShouldClose(window)) {
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }

        float t = (float)glfwGetTime();

        // Rendu CPU dans le pointeur brut
        render_backbuffer(backbuffer, BUFFER_W, BUFFER_H, t);

        // Upload vers la texture GPU
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, BUFFER_W, BUFFER_H, GL_RGBA, GL_UNSIGNED_BYTE, backbuffer);

        // Récupération de la taille actuelle de la fenêtre
        int win_w = 0;
        int win_h = 0;
        glfwGetFramebufferSize(window, &win_w, &win_h);

        // Nettoyage en noir (utile si la fenêtre est redimensionnée en non-carré)
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Calcul du carré basé sur la hauteur et centré horizontalement
        int dst_size = win_h;
        int x0 = (win_w - dst_size) / 2;

        // Copie directe avec Nearest Neighbor (et inversion Y pour origine en haut à gauche)
        glBindFramebuffer(GL_READ_FRAMEBUFFER, read_fbo);
        glBlitFramebuffer(0, BUFFER_H, BUFFER_W, 0,
                          x0, 0, x0 + dst_size, dst_size,
                          GL_COLOR_BUFFER_BIT, GL_NEAREST);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Nettoyage manuel propre
    glDeleteFramebuffers(1, &read_fbo);
    glDeleteTextures(1, &tex);
    free(backbuffer);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
