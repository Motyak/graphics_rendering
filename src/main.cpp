#include <GLFW/glfw3.h>
#include <iostream>

int main() {
    // 1. Initialisation de GLFW
    if (!glfwInit()) {
        std::cerr << "Erreur : impossible d'initialiser GLFW\n";
        return -1;
    }

    // 2. Création de la fenêtre et du contexte OpenGL
    GLFWwindow* window = glfwCreateWindow(800, 600, "Test GLFW 3.5.1 + MSVC", nullptr, nullptr);
    if (!window) {
        std::cerr << "Erreur : impossible de créer la fenêtre GLFW\n";
        glfwTerminate();
        return -1;
    }

    // 3. Activation du contexte OpenGL courant
    glfwMakeContextCurrent(window);

    // Affiche la version OpenGL détectée (preuve que wgl + opengl32 fonctionnent)
    std::cout << "GLFW initialise avec succes !\n";
    std::cout << "OpenGL Version : " << glGetString(GL_VERSION) << "\n";

    // 4. Boucle principale
    while (!glfwWindowShouldClose(window)) {
        // Couleur de fond (bleu-gris)
        glClearColor(0.15f, 0.25f, 0.35f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        // Échange les buffers et traite les événements clavier/souris
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // 5. Nettoyage
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
