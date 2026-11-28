#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>

static const int BUFFER_W = 256;
static const int BUFFER_H = 256;
static const int INIT_WIN_W = 900;
static const int INIT_WIN_H = 900;

// --- SHADERS GLSL EMBARQUES ---

static const char* VERTEX_SHADER_SRC = R"(
#version 330 core
out vec2 v_uv;
void main() {
    vec2 pos = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    v_uv = pos;
    gl_Position = vec4(pos * 2.0 - 1.0, 0.0, 1.0);
}
)";

static const char* FRAGMENT_SHADER_SRC = R"(
#version 330 core
in vec2 v_uv;
out vec4 FragColor;

uniform sampler2D u_tex;
uniform vec2 u_win_res;
uniform vec2 u_buf_res;
uniform int u_crt_enabled;

vec3 sample_nearest(vec2 uv) {
    vec2 texel = (floor(uv * u_buf_res) + 0.5) / u_buf_res;
    return texture(u_tex, texel).rgb;
}

vec3 sample_ambilight(vec2 uv) {
    vec3 sum = vec3(0.0);
    vec2 offset = vec2(0.035);
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            sum += texture(u_tex, clamp(uv + vec2(x, y) * offset, 0.02, 0.98)).rgb;
        }
    }
    return (sum / 9.0) * 0.35;
}

vec2 curve_crt(vec2 uv) {
    uv = uv * 2.0 - 1.0;
    vec2 offset = abs(uv.yx) / vec2(6.5, 6.5);
    uv = uv + uv * offset * offset;
    return uv * 0.5 + 0.5;
}

void main() {
    float aspect = u_win_res.x / u_win_res.y;
    vec2 square_uv = vec2((v_uv.x - 0.5) * aspect + 0.5, 1.0 - v_uv.y);

    if (square_uv.x < 0.0 || square_uv.x > 1.0) {
        vec2 bg_uv = vec2(v_uv.x, 1.0 - v_uv.y);
        FragColor = vec4(sample_ambilight(bg_uv), 1.0);
        return;
    }

    if (u_crt_enabled == 0) {
        FragColor = vec4(sample_nearest(square_uv), 1.0);
        return;
    }

    vec2 crt_uv = curve_crt(square_uv);
    if (crt_uv.x < 0.0 || crt_uv.x > 1.0 || crt_uv.y < 0.0 || crt_uv.y > 1.0) {
        FragColor = vec4(0.02, 0.02, 0.02, 1.0);
        return;
    }

    float shift = 0.0018;
    float r = mix(sample_nearest(crt_uv + vec2(shift, 0.0)).r, texture(u_tex, crt_uv + vec2(shift, 0.0)).r, 0.35);
    float g = mix(sample_nearest(crt_uv).g, texture(u_tex, crt_uv).g, 0.35);
    float b = mix(sample_nearest(crt_uv - vec2(shift, 0.0)).b, texture(u_tex, crt_uv - vec2(shift, 0.0)).b, 0.35);
    vec3 col = vec3(r, g, b);

    float scanline = 0.82 + 0.18 * sin(crt_uv.y * u_buf_res.y * 3.14159265 * 2.0);
    col *= scanline;

    float mask = 0.90 + 0.10 * sin(gl_FragCoord.x * 3.14159265);
    col *= mask;

    vec2 vig = crt_uv * (1.0 - crt_uv.yx);
    col *= pow(vig.x * vig.y * 16.0, 0.15);

    FragColor = vec4(col, 1.0);
}
)";

// --- UTILITAIRES SHADER ---

static GLuint compile_shader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, NULL);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(shader, sizeof(log), NULL, log);
        fprintf(stderr, "Erreur compilation shader:\n%s\n", log);
    }
    return shader;
}

static GLuint create_shader_program(const char* vs_src, const char* fs_src) {
    GLuint vs = compile_shader(GL_VERTEX_SHADER, vs_src);
    GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fs_src);

    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetProgramInfoLog(prog, sizeof(log), NULL, log);
        fprintf(stderr, "Erreur link shader program:\n%s\n", log);
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    return prog;
}

// --- RENDU CPU ---

static inline uint32_t pack_rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

static void render_backbuffer(uint32_t* pixels, int w, int h, float t) {
    for (int y = 0; y < h; ++y) {
        uint32_t* row = pixels + (y * w);
        for (int x = 0; x < w; ++x) {
            uint8_t c = (uint8_t)((x ^ y) + (int)(t * 60.0f));
            uint8_t r = c;
            uint8_t g = (uint8_t)(c * 0.5f + 127.0f * sinf(t * 2.0f));
            uint8_t b = (uint8_t)(255 - c);
            row[x] = pack_rgba(r, g, b);
        }
    }
}

// --- MAIN ---

int main(void) {
    if (!glfwInit()) return 1;

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif
    glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(INIT_WIN_W, INIT_WIN_H, "Backbuffer Engine", NULL, NULL);
    if (!window) { glfwTerminate(); return 1; }

    glfwMakeContextCurrent(window);

    int vsync_enabled = 1;
    glfwSwapInterval(vsync_enabled);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    uint32_t* backbuffer = (uint32_t*)malloc((size_t)(BUFFER_W * BUFFER_H) * sizeof(uint32_t));
    if (!backbuffer) return 1;

    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, BUFFER_W, BUFFER_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    GLuint dummy_vao = 0;
    glGenVertexArrays(1, &dummy_vao);
    glBindVertexArray(dummy_vao);

    GLuint shader_prog = create_shader_program(VERTEX_SHADER_SRC, FRAGMENT_SHADER_SRC);
    glUseProgram(shader_prog);

    GLint loc_win_res = glGetUniformLocation(shader_prog, "u_win_res");
    GLint loc_buf_res = glGetUniformLocation(shader_prog, "u_buf_res");
    GLint loc_crt     = glGetUniformLocation(shader_prog, "u_crt_enabled");

    glUniform2f(loc_buf_res, (float)BUFFER_W, (float)BUFFER_H);

    int crt_enabled = 1;
    int c_was_pressed = 0;
    int v_was_pressed = 0;

    // Variables pour le compteur de FPS et de performance
    double last_fps_time = glfwGetTime();
    int frame_count = 0;
    double cpu_time_accum = 0.0;
    char title_buf[160];

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            glfwSetWindowShouldClose(window, GLFW_TRUE);
        }

        // Touche C : Active/désactive le filtre CRT
        int c_pressed = (glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS);
        if (c_pressed && !c_was_pressed) {
            crt_enabled = !crt_enabled;
        }
        c_was_pressed = c_pressed;

        // Touche V : Active/désactive la V-Sync (pour tester la vitesse maximale)
        int v_pressed = (glfwGetKey(window, GLFW_KEY_V) == GLFW_PRESS);
        if (v_pressed && !v_was_pressed) {
            vsync_enabled = !vsync_enabled;
            glfwSwapInterval(vsync_enabled);
        }
        v_was_pressed = v_pressed;

        // Mesure précise du temps de calcul CPU pur
        double t_cpu_start = glfwGetTime();
        render_backbuffer(backbuffer, BUFFER_W, BUFFER_H, (float)now);
        cpu_time_accum += (glfwGetTime() - t_cpu_start);

        glBindTexture(GL_TEXTURE_2D, tex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, BUFFER_W, BUFFER_H, GL_RGBA, GL_UNSIGNED_BYTE, backbuffer);

        int win_w = 0, win_h = 0;
        glfwGetFramebufferSize(window, &win_w, &win_h);
        glViewport(0, 0, win_w, win_h);

        glUseProgram(shader_prog);
        glUniform2f(loc_win_res, (float)win_w, (float)win_h);
        glUniform1i(loc_crt, crt_enabled);

        glDrawArrays(GL_TRIANGLES, 0, 3);

        glfwSwapBuffers(window);
        glfwPollEvents();

        // Mise à jour du titre toutes les 0.25 secondes
        frame_count++;
        double elapsed = now - last_fps_time;
        if (elapsed >= 0.25) {
            double fps = (double)frame_count / elapsed;
            double avg_frame_ms = (elapsed / (double)frame_count) * 1000.0;
            double avg_cpu_ms = (cpu_time_accum / (double)frame_count) * 1000.0;

            snprintf(title_buf, sizeof(title_buf),
                     "FPS: %.0f (%.2f ms) | CPU Render: %.3f ms | [C] CRT: %s | [V] VSync: %s",
                     fps, avg_frame_ms, avg_cpu_ms,
                     crt_enabled ? "ON" : "OFF",
                     vsync_enabled ? "ON" : "OFF");
            glfwSetWindowTitle(window, title_buf);

            frame_count = 0;
            cpu_time_accum = 0.0;
            last_fps_time = now;
        }
    }

    glDeleteProgram(shader_prog);
    glDeleteVertexArrays(1, &dummy_vao);
    glDeleteTextures(1, &tex);
    free(backbuffer);

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
