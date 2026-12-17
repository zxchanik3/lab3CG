#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#define TINYOBJLOADER_IMPLEMENTATION
#include "tiny_obj_loader.h"

#include <iostream>
#include <vector>
#include <string>

const char* vertexShaderSource = R"(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aColor;
layout (location = 3) in vec2 aTexCoord;

out vec3 Normal;
out vec3 FragPos;
out vec3 Color;
out vec2 TexCoord;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main() {
    FragPos = vec3(model * vec4(aPos, 1.0));
    Normal = mat3(transpose(inverse(model))) * aNormal;
    Color = aColor;
    TexCoord = aTexCoord;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}
)";

const char* fragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;

in vec3 Normal;
in vec3 FragPos;
in vec3 Color;
in vec2 TexCoord;

uniform sampler2D playerTex;
uniform int useTexture;
uniform int isOutline;
uniform int isMountain;

void main() {
    // Режим обводки
    if (isOutline == 1) {
        FragColor = vec4(0.45, 0.92, 1.0, 1.0);
        return;
    }

    vec3 norm = normalize(Normal);
    vec3 baseColor = Color;

    if (useTexture == 1) {
        baseColor = texture(playerTex, TexCoord).rgb;
    }

    if (isMountain == 0) {
        vec3 mainLightDir = normalize(vec3(0.3, 0.8, 1.0));
        float diff = max(dot(norm, mainLightDir), 0.0);
        vec3 result = (vec3(0.45, 0.45, 0.52) + diff * 0.72) * baseColor;
        FragColor = vec4(result, 1.0);
        return;
    }

    if (max(Color.r, max(Color.g, Color.b)) < 0.15) {
        baseColor = vec3(0.06, 0.09, 0.14);
    }

    float brightness = (Color.r + Color.g + Color.b) / 3.0;
    if (brightness > 0.55) {
        baseColor *= vec3(0.38, 0.58, 0.72);
    }

    // Темне нічне базове освітлення для всієї гори
    vec3 mainLightDir = normalize(vec3(-0.3, 0.8, 0.7));
    float diff = max(dot(norm, mainLightDir), 0.0);
    vec3 ambient = vec3(0.11, 0.15, 0.22);
    vec3 result = (ambient + vec3(0.24, 0.34, 0.45) * diff) * baseColor;

    // Холодна синьо-бірюзова контурна підсвітка зліва + ледь помітна фіолетова справа
    float rimLeft  = max(dot(norm, normalize(vec3(-1.0, 0.15, 0.2))), 0.0);
    float rimRight = max(dot(norm, normalize(vec3( 1.0, 0.1, 0.2))), 0.0);
    result += vec3(0.12, 0.42, 0.65) * pow(rimLeft, 2.5) * 0.28;
    result += vec3(0.38, 0.14, 0.55) * pow(rimRight, 3.0) * 0.22;

    // Яскраве локальне червоно-рожеве світло від серця в темній печері
    vec3 heartPos = vec3(0.02, 1.88, 0.50);
    float dHeart = length(heartPos - FragPos);
    float attHeart = 1.0 / (1.0 + 3.0 * dHeart + 11.0 * dHeart * dHeart);
    result += vec3(1.0, 0.10, 0.32) * attHeart * 1.15;

    // Контрастний бірюзовий відблиск прямо біля кристалів
    vec3 crystalPos = vec3(0.22, 0.35, 1.25);
    float dCryst = length(crystalPos - FragPos);
    float attCryst = 1.0 / (1.0 + 4.0 * dCryst + 14.0 * dCryst * dCryst);
    result += vec3(0.15, 0.90, 1.0) * attCryst * 0.95;

    // Ефект прозорого неонового серця та яскравих кристалів
    float maxC = max(Color.r, max(Color.g, Color.b));
    float minC = min(Color.r, min(Color.g, Color.b));
    bool isRedHeart = (Color.r > 0.35 && Color.g < 0.2 && Color.b < 0.25 && FragPos.y < 2.3);
    bool isBrightCrystal = ((maxC - minC) > 0.35 && maxC > 0.45 && Color.r < 0.9 && FragPos.y < 0.85);

    if (isRedHeart) {
        vec3 viewDir = normalize(vec3(0.0, 1.5, 5.0) - FragPos);

        // Глибокий рубіновий колір
        vec3 edgeColor = vec3(0.40, 0.02, 0.13);
        vec3 coreColor = vec3(0.98, 0.10, 0.30);
        float ndotv = max(dot(norm, viewDir), 0.0);
        float centerFacing = pow(ndotv, 1.6);

        // Кристалічний блік
        vec3 specLight = normalize(vec3(0.60, 0.65, 0.85));
        vec3 halfDir = normalize(specLight + viewDir);
        float spec = pow(max(dot(norm, halfDir), 0.0), 28.0);

        // Легкий відблиск по бічних гранях
        float fresnel = pow(1.0 - ndotv, 3.0);

        result = mix(edgeColor, coreColor, 0.42 + 0.58 * centerFacing);
        result += vec3(1.0, 0.28, 0.48) * centerFacing * 0.22;
        result += vec3(1.0, 0.82, 0.90) * spec * 0.42;
        result += vec3(1.0, 0.45, 0.62) * fresnel * 0.25;
    } else if (isBrightCrystal) {
        result = Color * 1.15;
    }

    FragColor = vec4(result, 1.0);
}
)";

const char* skyVertexShaderSource = R"(
#version 330 core
out vec2 vUV;
void main() {
    vec2 pos[3] = vec2[](
        vec2(-1.0, -1.0),
        vec2( 3.0, -1.0),
        vec2(-1.0,  3.0)
    );
    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
    vUV = pos[gl_VertexID] * 0.5 + 0.5;
}
)";

const char* skyFragmentShaderSource = R"(
#version 330 core
out vec4 FragColor;
in vec2 vUV;
uniform float uTime;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

void main() {
    vec2 uv = vUV;

    // Глибокий нічний градієнт
    vec3 topColor    = vec3(0.04, 0.04, 0.11);
    vec3 midColor    = vec3(0.08, 0.06, 0.18);
    vec3 bottomColor = vec3(0.07, 0.06, 0.14);
    vec3 col = mix(bottomColor, midColor, smoothstep(0.0, 0.45, uv.y));
    col = mix(col, topColor, smoothstep(0.45, 1.0, uv.y));

    // Фіолетово-синє сяйво туманності за горою
    float glowLeft  = exp(-pow(length((uv - vec2(0.18, 0.36)) * vec2(1.1, 2.2)), 2.0) * 3.5);
    float glowRight = exp(-pow(length((uv - vec2(0.80, 0.58)) * vec2(1.0, 1.8)), 2.0) * 3.0);
    float glowBand  = exp(-pow((uv.y - (0.35 + 0.22 * uv.x)) * 3.2, 2.0)) * 0.45;
    col += vec3(0.32, 0.10, 0.42) * glowLeft * 0.55;
    col += vec3(0.16, 0.18, 0.48) * glowRight * 0.45;
    col += vec3(0.28, 0.12, 0.38) * glowBand * 0.35;

    // Дрібні зорі з мерехтінням
    vec2 grid = floor(uv * vec2(120.0, 68.0));
    vec2 f    = fract(uv * vec2(120.0, 68.0)) - 0.5;
    float r   = hash(grid);
    if (r > 0.965) {
        vec2 offset = (vec2(hash(grid + 1.3), hash(grid + 2.7)) - 0.5) * 0.55;
        float dist = length(f - offset);
        float twinkle = 0.65 + 0.35 * sin(uTime * (2.0 + r * 4.0) + r * 50.0);
        float star = smoothstep(0.16, 0.02, dist) * twinkle;
        vec3 starCol = mix(vec3(0.75, 0.85, 1.0), vec3(1.0, 0.88, 1.0), hash(grid + 5.1));
        col += starCol * star * 0.95;
    }

    // Більші яскраві зорі з промінцями
    vec2 gridBig = floor(uv * vec2(26.0, 15.0));
    vec2 fBig    = fract(uv * vec2(26.0, 15.0)) - 0.5;
    float rb     = hash(gridBig + 19.7);
    if (rb > 0.94) {
        vec2 offsetB = (vec2(hash(gridBig + 3.1), hash(gridBig + 7.4)) - 0.5) * 0.45;
        vec2 d = fBig - offsetB;
        float twinkleB = 0.7 + 0.3 * sin(uTime * (1.8 + rb * 3.0) + rb * 30.0);
        float core = smoothstep(0.10, 0.01, length(d));
        float crossRays = exp(-abs(d.x) * 35.0) * exp(-abs(d.y) * 9.0) +
                          exp(-abs(d.y) * 35.0) * exp(-abs(d.x) * 9.0);
        col += vec3(0.90, 0.93, 1.0) * (core + crossRays * 0.35) * twinkleB;
    }

    FragColor = vec4(col, 1.0);
}
)";

struct Vertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec3 color;
};

std::vector<Vertex> loadOBJ(const std::string& objPath, const std::string& mtlDir) {
    tinyobj::ObjReaderConfig config;
    config.mtl_search_path = mtlDir;

    tinyobj::ObjReader reader;
    if (!reader.ParseFromFile(objPath, config)) {
        if (!reader.Error().empty()) std::cerr << "TinyObjReader: " << reader.Error();
        return {};
    }

    auto& attrib = reader.GetAttrib();
    auto& shapes = reader.GetShapes();
    auto& materials = reader.GetMaterials();

    std::vector<Vertex> vertices;
    for (const auto& shape : shapes) {
        size_t index_offset = 0;
        for (size_t f = 0; f < shape.mesh.num_face_vertices.size(); f++) {
            int fv = shape.mesh.num_face_vertices[f];
            int matId = shape.mesh.material_ids[f];

            glm::vec3 color(0.8f, 0.8f, 0.8f);
            if (matId >= 0 && matId < (int)materials.size()) {
                color = glm::vec3(materials[matId].diffuse[0], materials[matId].diffuse[1], materials[matId].diffuse[2]);
            }

            for (int v = 0; v < fv; v++) {
                tinyobj::index_t idx = shape.mesh.indices[index_offset + v];
                Vertex vert{};
                vert.pos = {
                    attrib.vertices[3 * idx.vertex_index + 0],
                    attrib.vertices[3 * idx.vertex_index + 1],
                    attrib.vertices[3 * idx.vertex_index + 2]
                };
                if (idx.normal_index >= 0) {
                    vert.normal = {
                        attrib.normals[3 * idx.normal_index + 0],
                        attrib.normals[3 * idx.normal_index + 1],
                        attrib.normals[3 * idx.normal_index + 2]
                    };
                }
                vert.color = color;
                vertices.push_back(vert);
            }
            index_offset += fv;
        }
    }
    return vertices;
}

int main() {
    if (!glfwInit()) return -1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(1000, 800, "Celeste 3D", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) return -1;

    glEnable(GL_DEPTH_TEST);

    // Компіляція шейдерів
    unsigned int vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vertexShaderSource, nullptr);
    glCompileShader(vs);

    unsigned int fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs, 1, &fragmentShaderSource, nullptr);
    glCompileShader(fs);

    unsigned int shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vs);
    glAttachShader(shaderProgram, fs);
    glLinkProgram(shaderProgram);
    glDeleteShader(vs);
    glDeleteShader(fs);

    // Завантаження гори
    std::vector<Vertex> mountainVertices = loadOBJ("models/mountain.obj", "models/");
    std::cout << "Loaded mountain vertices: " << mountainVertices.size() << std::endl;

    unsigned int VAO, VBO;
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    glBufferData(GL_ARRAY_BUFFER, mountainVertices.size() * sizeof(Vertex), mountainVertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
    glEnableVertexAttribArray(2);

    // Завантаження полуниці
    std::vector<Vertex> strawberryVertices = loadOBJ("models/strawberry.obj", "models/");
    std::cout << "Loaded strawberry vertices: " << strawberryVertices.size() << std::endl;

    unsigned int strawVAO, strawVBO;
    glGenVertexArrays(1, &strawVAO);
    glGenBuffers(1, &strawVBO);

    glBindVertexArray(strawVAO);
    glBindBuffer(GL_ARRAY_BUFFER, strawVBO);
    glBufferData(GL_ARRAY_BUFFER, strawberryVertices.size() * sizeof(Vertex), strawberryVertices.data(), GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, color));
    glEnableVertexAttribArray(2);

    float cubeVerts[] = {
        // Задня грань
        -0.5f,-0.5f,-0.5f,  0, 0,-1,  0,0,   0.5f,-0.5f,-0.5f,  0, 0,-1,  1,0,   0.5f, 0.5f,-0.5f,  0, 0,-1,  1,1,
         0.5f, 0.5f,-0.5f,  0, 0,-1,  1,1,  -0.5f, 0.5f,-0.5f,  0, 0,-1,  0,1,  -0.5f,-0.5f,-0.5f,  0, 0,-1,  0,0,
        // Передня грань
        -0.5f,-0.5f, 0.5f,  0, 0, 1,  0,0,   0.5f,-0.5f, 0.5f,  0, 0, 1,  1,0,   0.5f, 0.5f, 0.5f,  0, 0, 1,  1,1,
         0.5f, 0.5f, 0.5f,  0, 0, 1,  1,1,  -0.5f, 0.5f, 0.5f,  0, 0, 1,  0,1,  -0.5f,-0.5f, 0.5f,  0, 0, 1,  0,0,
        // Ліва грань
        -0.5f, 0.5f, 0.5f, -1, 0, 0,  1,1,  -0.5f, 0.5f,-0.5f, -1, 0, 0,  0,1,  -0.5f,-0.5f,-0.5f, -1, 0, 0,  0,0,
        -0.5f,-0.5f,-0.5f, -1, 0, 0,  0,0,  -0.5f,-0.5f, 0.5f, -1, 0, 0,  1,0,  -0.5f, 0.5f, 0.5f, -1, 0, 0,  1,1,
        // Права грань
         0.5f, 0.5f, 0.5f,  1, 0, 0,  0,1,   0.5f, 0.5f,-0.5f,  1, 0, 0,  1,1,   0.5f,-0.5f,-0.5f,  1, 0, 0,  1,0,
         0.5f,-0.5f,-0.5f,  1, 0, 0,  1,0,   0.5f,-0.5f, 0.5f,  1, 0, 0,  0,0,   0.5f, 0.5f, 0.5f,  1, 0, 0,  0,1,
        // Нижня грань
        -0.5f,-0.5f,-0.5f,  0,-1, 0,  0,1,   0.5f,-0.5f,-0.5f,  0,-1, 0,  1,1,   0.5f,-0.5f, 0.5f,  0,-1, 0,  1,0,
         0.5f,-0.5f, 0.5f,  0,-1, 0,  1,0,  -0.5f,-0.5f, 0.5f,  0,-1, 0,  0,0,  -0.5f,-0.5f,-0.5f,  0,-1, 0,  0,1,
        // Верхня грань
        -0.5f, 0.5f,-0.5f,  0, 1, 0,  0,1,   0.5f, 0.5f,-0.5f,  0, 1, 0,  1,1,   0.5f, 0.5f, 0.5f,  0, 1, 0,  1,0,
         0.5f, 0.5f, 0.5f,  0, 1, 0,  1,0,  -0.5f, 0.5f, 0.5f,  0, 1, 0,  0,0,  -0.5f, 0.5f,-0.5f,  0, 1, 0,  0,1
    };

    unsigned int playerVAO, playerVBO;
    glGenVertexArrays(1, &playerVAO);
    glGenBuffers(1, &playerVBO);
    glBindVertexArray(playerVAO);
    glBindBuffer(GL_ARRAY_BUFFER, playerVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVerts), cubeVerts, GL_STATIC_DRAW);

    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glVertexAttrib3f(2, 1.0f, 1.0f, 1.0f);
    glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(3);

    // Текстура ГОЛОВИ 4x4
    unsigned char headTexData[] = {
        220,  45,  70,   240, 200, 170,   240, 200, 170,   220,  45,  70, // низ
        220,  45,  70,   240, 200, 170,   240, 200, 170,   220,  45,  70, // обличчя
        235,  55,  80,   235,  55,  80,   235,  55,  80,   235,  55,  80, // чубчик
        200,  35,  60,   220,  45,  70,   220,  45,  70,   200,  35,  60  // верхівка волосся
    };

    // Текстура ТІЛА 4x4
    unsigned char bodyTexData[] = {
        45,  55, 110,    45,  55, 110,    45,  55, 110,    45,  55, 110, // низ
        55,  80, 170,    65,  95, 195,    65,  95, 195,    55,  80, 170, // куртка
        65,  95, 195,    80, 115, 220,    80, 115, 220,    65,  95, 195, // куртка
       215,  45,  75,   235,  60,  90,   235,  60,  90,   215,  45,  75  // волосся ззаду
   };

    unsigned int headTex, bodyTex;
    glGenTextures(1, &headTex);
    glBindTexture(GL_TEXTURE_2D, headTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 4, 4, 0, GL_RGB, GL_UNSIGNED_BYTE, headTexData);

    glGenTextures(1, &bodyTex);
    glBindTexture(GL_TEXTURE_2D, bodyTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 4, 4, 0, GL_RGB, GL_UNSIGNED_BYTE, bodyTexData);

    // Вмикаємо буфер трафарету
    glEnable(GL_STENCIL_TEST);
    glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);

        glm::vec3 waypoints[4] = {
            glm::vec3(-0.18f, 0.945f, 0.78f),
            glm::vec3(0.0f,   1.11f,  0.615f),
            glm::vec3(0.255f, 1.20f,  0.60f),
            glm::vec3(0.69f,  1.395f, 0.375f)
        };

    // Компіляція шейдера неба
    unsigned int skyVS = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(skyVS, 1, &skyVertexShaderSource, NULL);
    glCompileShader(skyVS);

    unsigned int skyFS = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(skyFS, 1, &skyFragmentShaderSource, NULL);
    glCompileShader(skyFS);

    unsigned int skyShaderProgram = glCreateProgram();
    glAttachShader(skyShaderProgram, skyVS);
    glAttachShader(skyShaderProgram, skyFS);
    glLinkProgram(skyShaderProgram);
    glDeleteShader(skyVS);
    glDeleteShader(skyFS);

    unsigned int skyVAO;
    glGenVertexArrays(1, &skyVAO);

    // Параметри орбітальної камери навколо центру гори
    glm::vec3 cameraTarget(0.0f, 1.35f, 0.0f);
    float camYaw    = 0.0f;  // Кут вліво/вправо
    float camPitch  = 0.22f; // Кут вгору/вниз
    float camRadius = 5.5f;  // Дистанція до гори
    float lastFrame = 0.0f;

    while (!glfwWindowShouldClose(window)) {
        glClearColor(0.08f, 0.09f, 0.18f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
        glStencilMask(0x00);

        // Рендер нічного неба на задньому плані
        glDisable(GL_DEPTH_TEST);
        glUseProgram(skyShaderProgram);
        glUniform1f(glGetUniformLocation(skyShaderProgram, "uTime"), (float)glfwGetTime());
        glBindVertexArray(skyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEnable(GL_DEPTH_TEST);

        glUseProgram(shaderProgram);
        glUniform1i(glGetUniformLocation(shaderProgram, "useTexture"), 0);
        glUniform1i(glGetUniformLocation(shaderProgram, "isOutline"), 0);

        glm::mat4 model = glm::mat4(1.0f);
        model = glm::rotate(model, glm::radians(170.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::scale(model, glm::vec3(1.8f));

        float currentFrame = (float)glfwGetTime();
        float deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        // Обертання камери
        float rotSpeed  = 1.5f * deltaTime;
        float zoomSpeed = 3.5f * deltaTime;

        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
            camYaw -= rotSpeed;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
            camYaw += rotSpeed;
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
            camPitch += rotSpeed;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
            camPitch -= rotSpeed;

        // Наближення / віддалення
        if (glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS)
            camRadius -= zoomSpeed;
        if (glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS)
            camRadius += zoomSpeed;

        // Обмеження нахилу та зуму
        camPitch  = glm::clamp(camPitch, -0.25f, 1.15f);
        camRadius = glm::clamp(camRadius, 2.5f, 10.0f);

        // Перерахунок позиції камери на сфері навколо cameraTarget
        float camX = cameraTarget.x + camRadius * cos(camPitch) * sin(camYaw);
        float camY = cameraTarget.y + camRadius * sin(camPitch);
        float camZ = cameraTarget.z + camRadius * cos(camPitch) * cos(camYaw);

        glm::vec3 cameraPos(camX, camY, camZ);
        glm::mat4 view = glm::lookAt(cameraPos, cameraTarget, glm::vec3(0.0f, 1.0f, 0.0f));

        glm::mat4 projection = glm::perspective(glm::radians(45.0f), 1000.0f / 800.0f, 0.1f, 100.0f);

        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(model));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "view"), 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "projection"), 1, GL_FALSE, glm::value_ptr(projection));

        glBindVertexArray(VAO);
        glUniform1i(glGetUniformLocation(shaderProgram, "isMountain"), 1);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)mountainVertices.size());

        // Орбітальний рендер кількох полуниць навколо гори
        float time = (float)glfwGetTime();
        int strawCount = 4;

        glBindVertexArray(strawVAO);
        for (int i = 0; i < strawCount; i++) {
            float angle = time * 1.2f + i * (glm::two_pi<float>() / strawCount);

            // Радіус орбіти та висота
            float radius = 2.0f - (i * 0.25f);
            float height = 0.8f + (i * 0.55f) + sin(time * 3.0f + i) * 0.1f;

            float x = cos(angle) * radius;
            float z = sin(angle) * radius;

            glm::mat4 strawModel = glm::mat4(1.0f);
            strawModel = glm::translate(strawModel, glm::vec3(x, height, z));
            // Поворот самої ягоди навколо своєї осі під час польоту
            strawModel = glm::rotate(strawModel, time * 2.5f + i, glm::vec3(0.0f, 1.0f, 0.0f));
            strawModel = glm::scale(strawModel, glm::vec3(0.22f));

            glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(strawModel));
            glUniform1i(glGetUniformLocation(shaderProgram, "isMountain"), 0);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)strawberryVertices.size());
        }

        // Автоматичний маршрут гравця по колу
        float cycleTime = fmod(time, 4.0f);
        glm::vec3 currentPos = waypoints[0];
        float vanishScale = 1.0f;

        if (cycleTime < 1.0f) {
            // 1 -> 2: стрибок по дузі на другий блок
            float t = cycleTime;
            currentPos = glm::mix(waypoints[0], waypoints[1], t);
            currentPos.y += sin(t * glm::pi<float>()) * 0.22f;
        } else if (cycleTime < 2.0f) {
            // 2 -> 3: стрибок на похилу платформу
            float t = cycleTime - 1.0f;
            currentPos = glm::mix(waypoints[1], waypoints[2], t);
            currentPos.y += sin(t * glm::pi<float>()) * 0.18f;
        } else if (cycleTime < 3.3f) {
            // 3 -> 4: пробіжка вгору по платформі
            float t = (cycleTime - 2.0f) / 1.3f;
            currentPos = glm::mix(waypoints[2], waypoints[3], t);
        } else {
            // Точка 4: зникнення
            float t = (cycleTime - 3.3f) / 0.7f;
            currentPos = waypoints[3];
            vanishScale = glm::max(0.0f, 1.0f - t);
        }

        float s = 0.667f * vanishScale;

        glBindVertexArray(playerVAO);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, bodyTex);
        glUniform1i(glGetUniformLocation(shaderProgram, "playerTex"), 0);

        // ПРОХІД 1: малюємо гравця з текстурою і записуємо "1" у Stencil Buffer
        glStencilFunc(GL_ALWAYS, 1, 0xFF);
        glStencilMask(0xFF);
        glUniform1i(glGetUniformLocation(shaderProgram, "useTexture"), 1);
        glUniform1i(glGetUniformLocation(shaderProgram, "isOutline"), 0);

        glm::mat4 body = glm::translate(glm::mat4(1.0f), currentPos);
        body = glm::scale(body, glm::vec3(0.12f * s, 0.16f * s, 0.12f * s));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(body));
        glDrawArrays(GL_TRIANGLES, 0, 36);

        glBindTexture(GL_TEXTURE_2D, headTex);
        glm::mat4 head = glm::translate(glm::mat4(1.0f), currentPos + glm::vec3(0.0f, 0.13f * s, 0.0f));
        head = glm::scale(head, glm::vec3(0.10f * s, 0.10f * s, 0.10f * s));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(head));
        glDrawArrays(GL_TRIANGLES, 0, 36);

        // ПРОХІД 2: малюємо збільшений контур там, де НЕ "1" у Stencil Buffer
        glStencilFunc(GL_NOTEQUAL, 1, 0xFF);
        glStencilMask(0x00);
        glUniform1i(glGetUniformLocation(shaderProgram, "useTexture"), 0);
        glUniform1i(glGetUniformLocation(shaderProgram, "isOutline"), 1);

        float outlineScale = 1.08f;
        glm::mat4 bodyOut = glm::translate(glm::mat4(1.0f), currentPos);
        bodyOut = glm::scale(bodyOut, glm::vec3(0.12f * s * outlineScale, 0.16f * s * outlineScale, 0.12f * s * outlineScale));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(bodyOut));
        glDrawArrays(GL_TRIANGLES, 0, 36);

        glm::mat4 headOut = glm::translate(glm::mat4(1.0f), currentPos + glm::vec3(0.0f, 0.13f * s, 0.0f));
        headOut = glm::scale(headOut, glm::vec3(0.10f * s * outlineScale, 0.10f * s * outlineScale, 0.10f * s * outlineScale));
        glUniformMatrix4fv(glGetUniformLocation(shaderProgram, "model"), 1, GL_FALSE, glm::value_ptr(headOut));
        glDrawArrays(GL_TRIANGLES, 0, 36);

        // Повертаємо стандартні стани OpenGL
        glStencilMask(0xFF);
        glStencilFunc(GL_ALWAYS, 0, 0xFF);
        glUniform1i(glGetUniformLocation(shaderProgram, "isOutline"), 0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &VAO);
    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &strawVAO);
    glDeleteBuffers(1, &strawVBO);
    glDeleteVertexArrays(1, &skyVAO);
    glDeleteProgram(skyShaderProgram);
    glDeleteVertexArrays(1, &playerVAO);
    glDeleteBuffers(1, &playerVBO);
    glDeleteTextures(1, &headTex);
    glDeleteTextures(1, &bodyTex);
    glDeleteProgram(shaderProgram);
    glfwTerminate();
    return 0;
}