//bruh moment 
//meow:3c

#include <GL/glew.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <curl/curl.h>
#include <vector>
#include <string>
#include <sstream>
#include <fstream>
#include <iostream>
#include <cmath>
#include <ctime>
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static constexpr float AU_TO_SIM = 5000.0f;

float simSpeed = 1.0f;
std::string selectedBodyName = "";
float labelTimer = 0.0f;
const float LABEL_DURATION = 3.0f; // seconds to show label
const char* vertSrc = R"(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform vec3 lightPos;
uniform bool isMarker;
uniform float pointSize;
out float lightIntensity;
void main() {
    gl_Position  = projection * view * model * vec4(aPos, 1.0);
    gl_PointSize = isMarker ? pointSize : 1.0;
    vec3 worldPos = (model * vec4(aPos, 1.0)).xyz;
    vec3 normal   = normalize(mat3(transpose(inverse(model))) * aPos);
    vec3 toLight  = normalize(lightPos - worldPos);
    lightIntensity = max(dot(normal, toLight), 0.05);
}
)";

const char* fragSrc = R"(
#version 330 core
in  float lightIntensity;
out vec4  FragColor;
uniform vec4 objectColor;
uniform bool isSun;
uniform bool isRing;
uniform bool isOrbit;
uniform bool isMarker;
void main() {
    if (isMarker) {
        FragColor = objectColor;
    } else if (isSun || isOrbit) {
        FragColor = objectColor;
    } else if (isRing) {
        FragColor = vec4(objectColor.rgb * 0.75, objectColor.a);
    } else {
        float light = clamp(0.05 + lightIntensity, 0.0, 1.0);
        FragColor = vec4(objectColor.rgb * light, objectColor.a);
    }
}
)";

GLuint buildShader() {
    auto compile = [](GLenum type, const char* src) {
        GLuint s = glCreateShader(type);
        glShaderSource(s, 1, &src, nullptr);
        glCompileShader(s);
        GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char buf[512]; glGetShaderInfoLog(s, 512, nullptr, buf);
            std::cerr << "Shader error: " << buf << "\n";
        }
        return s;
    };
    GLuint vs = compile(GL_VERTEX_SHADER,   vertSrc);
    GLuint fs = compile(GL_FRAGMENT_SHADER, fragSrc);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs); glDeleteShader(fs);
    return prog;
}

//camera

glm::vec3 cameraPos(0.0f, 150000.0f, 400000.0f);
glm::vec3 cameraFront = glm::normalize(glm::vec3(0.0f, -0.4f, -1.0f));
glm::vec3 cameraUp(0.0f, 1.0f, 0.0f);
float yaw = -90.0f, pitch = -30.0f;
float lastX = 0, lastY = 0;
float deltaTime = 0.0f, lastFrame = 0.0f;
bool  firstMouse = true;
int   W = 1280, H = 720;

void updateCameraVectors() {
    cameraFront = glm::normalize(glm::vec3(
        cos(glm::radians(yaw)) * cos(glm::radians(pitch)),
        sin(glm::radians(pitch)),
        sin(glm::radians(yaw)) * cos(glm::radians(pitch))
    ));
}

void mouseCallback(GLFWwindow*, double xpos, double ypos) {
    if (firstMouse) { lastX = (float)xpos; lastY = (float)ypos; firstMouse = false; }
    float dx = (float)xpos - lastX, dy = lastY - (float)ypos;
    lastX = (float)xpos; lastY = (float)ypos;
    yaw   += dx * 0.08f;
    pitch += dy * 0.08f;
    pitch  = glm::clamp(pitch, -89.0f, 89.0f);
    updateCameraVectors();
}

void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods) {
    if (button == GLFW_MOUSE_BUTTON_LEFT && action == GLFW_PRESS) {
        extern bool triggerSelection;
        triggerSelection = true;
    }
}
bool triggerSelection = false;

void processKeys(GLFWwindow* w) {
    float base = 40000.0f;
    if (glfwGetKey(w, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) base *= 15.0f;
    if (glfwGetKey(w, GLFW_KEY_LEFT_ALT)     == GLFW_PRESS) base *= 0.1f;
    float mv = base * deltaTime, lk = 50.0f * deltaTime;
    glm::vec3 right = glm::normalize(glm::cross(cameraFront, cameraUp));

    if (glfwGetKey(w, GLFW_KEY_W)          == GLFW_PRESS) cameraPos += mv * cameraFront;
    if (glfwGetKey(w, GLFW_KEY_S)          == GLFW_PRESS) cameraPos -= mv * cameraFront;
    if (glfwGetKey(w, GLFW_KEY_A)          == GLFW_PRESS) cameraPos -= mv * right;
    if (glfwGetKey(w, GLFW_KEY_D)          == GLFW_PRESS) cameraPos += mv * right;
    if (glfwGetKey(w, GLFW_KEY_SPACE)      == GLFW_PRESS) cameraPos += mv * cameraUp;
    if (glfwGetKey(w, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) cameraPos -= mv * cameraUp;
    if (glfwGetKey(w, GLFW_KEY_UP)         == GLFW_PRESS) pitch += lk;
    if (glfwGetKey(w, GLFW_KEY_DOWN)       == GLFW_PRESS) pitch -= lk;
    if (glfwGetKey(w, GLFW_KEY_LEFT)       == GLFW_PRESS) yaw   -= lk;
    if (glfwGetKey(w, GLFW_KEY_RIGHT)      == GLFW_PRESS) yaw   += lk;
    pitch = glm::clamp(pitch, -89.0f, 89.0f);
    updateCameraVectors();
    if (glfwGetKey(w, GLFW_KEY_Q) == GLFW_PRESS) glfwSetWindowShouldClose(w, true);

    static bool pp = false, mp = false;
    bool pn = glfwGetKey(w, GLFW_KEY_EQUAL) == GLFW_PRESS;
    bool mn = glfwGetKey(w, GLFW_KEY_MINUS)  == GLFW_PRESS;
    if (pn && !pp) simSpeed *= 2.0f;
    if (mn && !mp) simSpeed /= 2.0f;
    pp = pn; mp = mn;
}

//time helpers

double getDaysSinceJ2000() {
    auto now = std::chrono::system_clock::now();
    double sec = std::chrono::duration_cast<std::chrono::milliseconds>(
                     now.time_since_epoch()).count() / 1000.0;
    return (sec - 946728000.0) / 86400.0;
}

double computeGMST_rad(double d) {
    // fingers crossed J2000
    // d is days since J2000
    double g = fmod(280.46061837 + 360.98564736629 * d, 360.0);
    if (g < 0.0) g += 360.0;
    
    // convert to sigma radiant valorants radian
    return g * M_PI / 180.0;
}

void getDateStrings(std::string& today, std::string& tomorrow) {
    auto now   = std::chrono::system_clock::now();
    std::time_t t0 = std::chrono::system_clock::to_time_t(now);
    std::time_t t1 = t0 + 86400;
    char buf[16];
    auto fmt = [&](std::time_t t) -> std::string {
        std::tm* tm = std::gmtime(&t);
        strftime(buf, sizeof(buf), "%Y-%m-%d", tm);
        return buf;
    };
    today    = fmt(t0);
    tomorrow = fmt(t1);
}

//calc location+ earth spin
const float EARTH_ROT_SPEED = 2.0f * (float)M_PI / 86164.0f;
const float ENG_LAT     = glm::radians(51.4778f);
const float ENG_LON_OFF = glm::radians(0.0f);    
float earthRotAngle = 0.0f;
const float EARTH_SYNC_OFFSET = glm::radians(15.0f); //15 degrees each hour

glm::vec3 englandWorldPos(const glm::vec3& earthPos, float earthR) {
    float lon = earthRotAngle + ENG_LON_OFF;
    float r   = earthR * 1.03f;
    return earthPos + glm::vec3(r * cosf(ENG_LAT) * cosf(lon),
                                r * sinf(ENG_LAT),
                                r * cosf(ENG_LAT) * sinf(lon));
}

//mesh helpers

glm::vec3 spherePoint(float r, float t, float p) {
    return { r*sinf(t)*cosf(p), r*cosf(t), r*sinf(t)*sinf(p) };
}
std::vector<float> makeSphere(float radius, int stacks=24, int sectors=24) {
    std::vector<float> v;
    for (int i=0;i<stacks;i++) {
        float t1=(float)i/stacks*(float)M_PI, t2=(float)(i+1)/stacks*(float)M_PI;
        for (int j=0;j<sectors;j++) {
            float p1=(float)j/sectors*2*(float)M_PI, p2=(float)(j+1)/sectors*2*(float)M_PI;
            auto a=spherePoint(radius,t1,p1),b=spherePoint(radius,t1,p2);
            auto c=spherePoint(radius,t2,p1),d=spherePoint(radius,t2,p2);
            v.insert(v.end(),{a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z});
            v.insert(v.end(),{b.x,b.y,b.z,d.x,d.y,d.z,c.x,c.y,c.z});
        }
    }
    return v;
}
std::vector<float> makeRing(float in, float out) {
    std::vector<float> v; int s=80;
    for (int i=0;i<s;i++) {
        float a1=(float)i/s*2*(float)M_PI, a2=(float)(i+1)/s*2*(float)M_PI;
        float ix1=cosf(a1)*in,iz1=sinf(a1)*in,ox1=cosf(a1)*out,oz1=sinf(a1)*out;
        float ix2=cosf(a2)*in,iz2=sinf(a2)*in,ox2=cosf(a2)*out,oz2=sinf(a2)*out;
        v.insert(v.end(),{ix1,0,iz1,ox1,0,oz1,ix2,0,iz2,ox1,0,oz1,ox2,0,oz2,ix2,0,iz2});
    }
    return v;
}
std::vector<float> makeOrbitCircle(float radius, float inclination) {
    std::vector<float> v; float incl=glm::radians(inclination);
    for (int i=0;i<=300;i++) {
        float a=(float)i/300.0f*2*(float)M_PI;
        v.push_back(radius*cosf(a));
        v.push_back(radius*sinf(a)*sinf(incl));
        v.push_back(radius*sinf(a)*cosf(incl));
    }
    return v;
}
GLuint uploadMesh(const std::vector<float>& verts, GLuint& outVBO) {
    GLuint VAO,VBO;
    glGenVertexArrays(1,&VAO); glGenBuffers(1,&VBO);
    glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER,VBO);
    glBufferData(GL_ARRAY_BUFFER,verts.size()*sizeof(float),verts.data(),GL_STATIC_DRAW);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);
    glEnableVertexAttribArray(0);
    outVBO=VBO; return VAO;
}

//bodystruct :3c

struct Body {
    std::string name, parentName;
    int parentIdx=-1;
    float orbitRadius,orbitAngle=0,orbitSpeed,orbitInclination,visualRadius,j2000Long;
    glm::vec4 color;
    bool isSun=false,hasRing=false;
    float ringInner,ringOuter;
    glm::vec4 ringColor;
    glm::vec3 worldPos;
    GLuint VAO=0,VBO=0,ringVAO=0,ringVBO=0,orbitVAO=0,orbitVBO=0;
    size_t vertCount=0,ringVertCount=0,orbitVertCount=0;
};

std::vector<Body> loadConfig(const std::string& path) {
    std::vector<Body> bodies;
    std::ifstream file(path);
    if (!file.is_open()) { 
        std::cerr << "Cannot open config.txt\n"; 
        return bodies; 
    }
    std::cout << "[Config] Successfully opened config.txt\n";
    std::string line;
    while (std::getline(file,line)) {
        if (line.empty()||line[0]=='#') continue;
        std::stringstream ss(line);
        std::string type; ss>>type;
        if (type=="speed") { 
            ss>>simSpeed; 
            std::cout << "[Config] Simulation speed set to: " << simSpeed << "\n";
        }
        else if (type=="body") {
            Body b; std::string parent; float r,g,bl;
            ss>>b.name>>parent>>b.orbitRadius>>b.orbitSpeed>>b.orbitInclination>>b.visualRadius>>r>>g>>bl>>b.j2000Long;
            b.parentName=(parent=="None")?"":parent;
            b.isSun=(b.orbitRadius==0&&b.parentName=="");
            b.color=glm::vec4(r,g,bl,1.0f);
            if (!b.isSun) b.orbitSpeed=2.0f*(float)M_PI/(b.orbitSpeed*31536000.0f);
            bodies.push_back(b);
        }
        else if (type=="ring") {
            std::string target; float in,out,r,g,bl,a;
            ss>>target>>in>>out>>r>>g>>bl>>a;
            for (auto& b:bodies) if (b.name==target) {
                b.hasRing=true;b.ringInner=in;b.ringOuter=out;
                b.ringColor=glm::vec4(r,g,bl,a);
            }
        }
    }
    for (auto& b:bodies) {
        if (!b.parentName.empty())
            for (size_t i=0;i<bodies.size();++i)
                if (bodies[i].name==b.parentName){b.parentIdx=(int)i;break;}
        auto sv=makeSphere(b.visualRadius);
        b.vertCount=sv.size()/3; b.VAO=uploadMesh(sv,b.VBO);
        if (!b.isSun){
            auto ov=makeOrbitCircle(b.orbitRadius,b.orbitInclination);
            b.orbitVertCount=ov.size()/3; b.orbitVAO=uploadMesh(ov,b.orbitVBO);
        }
        if (b.hasRing){
            auto rv=makeRing(b.ringInner,b.ringOuter);
            b.ringVertCount=rv.size()/3; b.ringVAO=uploadMesh(rv,b.ringVBO);
        }
    }
    return bodies;
}

//tracking the cool cubes in the sky!
struct Spacecraft {
    std::string  name;
    std::string  horizonsId;
    glm::vec4    color;
    glm::vec3    simPos;
    bool         fetched = false;
    GLuint       VAO = 0;
    size_t       vertCount = 0;
};

static size_t curlWrite(void* data, size_t sz, size_t nmemb, std::string* out) {
    out->append((char*)data, sz * nmemb);
    return sz * nmemb;
}

bool parseHorizonsXYZ(const std::string& resp, double& x, double& y, double& z) {
    size_t soe = resp.find("$$SOE");
    if (soe == std::string::npos) {
        std::cerr << "[Horizons] $$SOE marker not found in response.\n";
        return false;
    }
    size_t xpos = resp.find(" X =", soe);
    if (xpos == std::string::npos) return false;
    std::string seg = resp.substr(xpos, 120);
    for (char& c : seg) if (c=='=') c=' ';
    double vx, vy, vz;
    if (sscanf(seg.c_str(), " X %lf Y %lf Z %lf", &vx, &vy, &vz) == 3) {
        x = vx; y = vy; z = vz;
        return true;
    }
    return false;
}

bool fetchHorizons(Spacecraft& sc) {
    std::string today, tomorrow;
    getDateStrings(today, tomorrow);

    std::string url =
        "https://ssd.jpl.nasa.gov/api/horizons.api"
        "?format=text"
        "&COMMAND=" + sc.horizonsId +
        "&OBJ_DATA=NO"
        "&MAKE_EPHEM=YES"
        "&EPHEM_TYPE=VECTORS"
        "&CENTER=500%4010"
        "&START_TIME=" + today +
        "&STOP_TIME="  + tomorrow +
        "&STEP_SIZE=1d"
        "&VEC_TABLE=1"
        "&REF_PLANE=ECLIPTIC"
        "&OUT_UNITS=KM-S";

    CURL* curl = curl_easy_init();
    if (!curl) return false;

    std::string response;
    curl_easy_setopt(curl, CURLOPT_URL,           url.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWrite);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA,     &response);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT,       15L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_USERAGENT,     "SolarSystemSim/1.0");

    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        std::cerr << "[Horizons] curl error for " << sc.name
                  << ": " << curl_easy_strerror(res) << "\n";
        return false;
    }

    double hx, hy, hz;
    if (!parseHorizonsXYZ(response, hx, hy, hz)) {
        std::cerr << "[Horizons] Parse failed for " << sc.name << "\n";
        return false;
    }

    const double KM_PER_AU = 149597870.7;
    sc.simPos = glm::vec3(
        (float)(hx / KM_PER_AU) * AU_TO_SIM,
        (float)(hz / KM_PER_AU) * AU_TO_SIM,
        (float)(hy / KM_PER_AU) * AU_TO_SIM
    );
    sc.fetched = true;

    std::cout << "[Horizons] " << sc.name
              << " pos (sim): " << sc.simPos.x
              << ", "           << sc.simPos.y
              << ", "           << sc.simPos.z
              << "  (" << glm::length(sc.simPos) / AU_TO_SIM << " AU)\n";
    return true;
}

struct SpacecraftManager {
    std::vector<Spacecraft>   craft;
    std::mutex                mtx;
    std::atomic<bool>         running { true };
    float                     refreshSecs = 60.0f;

    void init() {
        struct Def { const char* name; const char* id; float r,g,b; };
        static const Def defs[] = {
            { "Voyager 1",          "-31",  1.0f, 0.9f, 0.1f },
            { "Voyager 2",          "-32",  0.1f, 0.9f, 1.0f },
            { "New Horizons",       "-98",  0.8f, 0.2f, 1.0f },
            { "Parker Solar Probe", "-96",  1.0f, 0.4f, 0.0f },
        };
        std::vector<float> origin = {0.0f, 0.0f, 0.0f};
        for (auto& d : defs) {
            Spacecraft sc;
            sc.name       = d.name;
            sc.horizonsId = d.id;
            sc.color      = glm::vec4(d.r, d.g, d.b, 1.0f);
            sc.simPos     = glm::vec3(0.0f);
            sc.vertCount  = 1;
            GLuint vbo;
            sc.VAO = uploadMesh(origin, vbo);
            craft.push_back(std::move(sc));
        }
    }

    void fetchLoop() {
        while (running) {
            std::cout << "[Horizons] Fetching " << craft.size()
                      << " spacecraft positions...\n";
            for (auto& sc : craft) {
                if (!running) break;
                Spacecraft tmp = sc;
                bool ok = fetchHorizons(tmp);
                if (ok) {
                    std::lock_guard<std::mutex> lk(mtx);
                    sc.simPos  = tmp.simPos;
                    sc.fetched = true;
                }
            }
            auto wakeAt = std::chrono::steady_clock::now()
                        + std::chrono::seconds((int)refreshSecs);
            while (running && std::chrono::steady_clock::now() < wakeAt)
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }

    void startThread() {
        std::thread([this]{ fetchLoop(); }).detach();
    }

    void stop() { running = false; }
};

//asteroid and keiper belt!

struct Belt {
    struct Particle { float r, angle, speed, incl; };
    std::vector<Particle> particles;
    std::vector<float>    verts;
    GLuint VAO = 0, VBO = 0;

    void init(float innerAU, float outerAU, int n, float maxInclDeg, unsigned seed) {
        srand(seed);
        float earthSpeed = 2.0f * (float)M_PI / 31536000.0f;
        float earthR     = AU_TO_SIM;
        float inner = innerAU * AU_TO_SIM, outer = outerAU * AU_TO_SIM;
        for (int i = 0; i < n; i++) {
            Particle p;
            p.r     = inner + ((float)rand()/RAND_MAX) * (outer - inner);
            p.angle = ((float)rand()/RAND_MAX) * 2.0f * (float)M_PI;
            p.speed = earthSpeed * sqrtf(earthR / p.r);  // Kepler v ∝ 1/√r
            p.incl  = glm::radians((((float)rand()/RAND_MAX) * 2.0f - 1.0f) * maxInclDeg);
            particles.push_back(p);
        }
        verts.resize(n * 3, 0.0f);

        glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
        glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
    }

    void update(float simSpeed, float dt) {
        for (size_t i = 0; i < particles.size(); i++) {
            auto& p = particles[i];
            p.angle += p.speed * simSpeed * dt;
            verts[i*3+0] = p.r * cosf(p.angle);
            verts[i*3+1] = p.r * sinf(p.angle) * sinf(p.incl);
            verts[i*3+2] = p.r * sinf(p.angle) * cosf(p.incl);
        }
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(float), verts.data());
    }

    void draw(GLuint shader, GLint uModel, GLint uColor, GLint uMarker, GLint uPointSz,
              glm::vec4 col, float ptSize) {
        glUniform1i(uMarker, 1);
        glUniform1f(uPointSz, ptSize);
        glUniform4f(uColor, col.r, col.g, col.b, col.a);
        glm::mat4 id(1.0f);
        glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(id));
        glBindVertexArray(VAO);
        glDrawArrays(GL_POINTS, 0, (GLsizei)particles.size());
        glUniform1i(uMarker, 0);
        glUniform1f(uPointSz, 1.0f);
    }
};

//resonant and matt proxy trojan mentioned g roups
struct ResonantGroup {
    struct Particle { float a, ecc, meanAnomaly, incl, phase, libAmplitude; };
    std::vector<Particle> particles;
    std::vector<float>    verts;
    GLuint VAO = 0, VBO = 0;

    void initHildas(int n, unsigned seed) {
        srand(seed);
        float hildaA = 3.97f * AU_TO_SIM;
        for (int i = 0; i < n; i++) {
            Particle p;
            p.a = hildaA * (0.95f + ((float)rand()/RAND_MAX) * 0.1f);
            p.ecc = 0.1f + ((float)rand()/RAND_MAX) * 0.2f;
            p.incl = glm::radians(((float)rand()/RAND_MAX) * 15.0f);
            // Hilda phase: important for triangular shape in 3:2 resonance
            p.meanAnomaly = ((float)rand()/RAND_MAX) * 2.0f * (float)M_PI;
            particles.push_back(p);
        }
        verts.resize(n * 3, 0.0f);
        glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
        glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
    }

    void initTrojans(bool isL4, int n, unsigned seed) {
        srand(seed);
        float jupiterA = 5.204f * AU_TO_SIM;
        float centerOffset = isL4 ? glm::radians(60.0f) : glm::radians(-60.0f);
        for (int i = 0; i < n; i++) {
            Particle p;
            p.a = jupiterA * (0.99f + ((float)rand()/RAND_MAX) * 0.02f);
            p.ecc = ((float)rand()/RAND_MAX) * 0.12f;
            p.incl = glm::radians(((float)rand()/RAND_MAX) * 25.0f);
            p.libAmplitude = glm::radians(5.0f + ((float)rand()/RAND_MAX) * 15.0f);
            p.phase = ((float)rand()/RAND_MAX) * 2.0f * (float)M_PI;
            p.meanAnomaly = centerOffset; // base pos            
	    particles.push_back(p);
        }
        verts.resize(n * 3, 0.0f);
        glGenVertexArrays(1, &VAO); glGenBuffers(1, &VBO);
        glBindVertexArray(VAO); glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
    }

    void updateHildas(float jupiterAngle, float simSpeed, float dt) {
        //hilda mean motion is 1.5x jupiter
        // oh and hildas trace a triangle
        for (size_t i = 0; i < particles.size(); i++) {
            auto& p = particles[i];
            p.meanAnomaly += (1.5f * 2.0f * (float)M_PI / (11.86f * 31536000.0f)) * simSpeed * dt;
            

            float varpi = jupiterAngle; //  perihelion aligns with jupiters position apparently
            float trueAnomaly = p.meanAnomaly; // elliptic motion :eyes:
            float r = p.a * (1.0f - p.ecc * cosf(trueAnomaly - varpi));
            float angle = p.meanAnomaly;
            
            verts[i*3+0] = r * cosf(angle);
            verts[i*3+1] = r * sinf(angle) * sinf(p.incl);
            verts[i*3+2] = r * sinf(angle) * cosf(p.incl);
        }
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(float), verts.data());
    }

    void updateTrojans(float jupiterAngle, float simSpeed, float dt) {
        // trojans go  around L4/L5 with a period of ~150 years
        float librationPeriod = 150.0f * 31536000.0f;
        for (size_t i = 0; i < particles.size(); i++) {
            auto& p = particles[i];
            p.phase += (2.0f * (float)M_PI / librationPeriod) * simSpeed * dt;
            
            float currentLibration = p.libAmplitude * sinf(p.phase);
            float angle = jupiterAngle + p.meanAnomaly + currentLibration;
            float r = p.a * (1.0f - p.ecc * cosf(p.phase * 0.1f)); // Visual eccentricity
            
            verts[i*3+0] = r * cosf(angle);
            verts[i*3+1] = r * sinf(angle) * sinf(p.incl);
            verts[i*3+2] = r * sinf(angle) * cosf(p.incl);
        }
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferSubData(GL_ARRAY_BUFFER, 0, verts.size() * sizeof(float), verts.data());
    }

    void draw(GLuint shader, GLint uModel, GLint uColor, GLint uMarker, GLint uPointSz,
              glm::vec4 col, float ptSize) {
        glUniform1i(uMarker, 1);
        glUniform1f(uPointSz, ptSize);
        glUniform4f(uColor, col.r, col.g, col.b, col.a);
        glm::mat4 id(1.0f);
        glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(id));
        glBindVertexArray(VAO);
        glDrawArrays(GL_POINTS, 0, (GLsizei)particles.size());
        glUniform1i(uMarker, 0);
        glUniform1f(uPointSz, 1.0f);
    }
};

//h bomb comet!
float solveKepler(float M, float e) {
    float E = M;
    for (int i = 0; i < 50; i++)
        E -= (E - e * sinf(E) - M) / (1.0f - e * cosf(E));
    return E;
}

struct Comet {
    float a, ecc, incl, argPeri, ascNode, meanMotion, meanAnomaly;
    glm::vec3 worldPos;
    glm::vec4 color;
    std::string name;

    GLuint bodyVAO = 0;
    size_t bodyVerts = 0;
    GLuint tailVAO = 0, tailVBO = 0;

    void init(const char* n, float semiMajorAU, float e, float inclDeg,
              float argPeriDeg, float ascNodeDeg, float periodYears,
              float j2000MeanAnomDeg, glm::vec4 col) {
        name = n;
        a         = semiMajorAU * AU_TO_SIM;
        ecc       = e;
        incl      = glm::radians(inclDeg);
        argPeri   = glm::radians(argPeriDeg);
        ascNode   = glm::radians(ascNodeDeg);
        color     = col;
        meanMotion  = 2.0f * (float)M_PI / (periodYears * 31536000.0f);
        double d  = getDaysSinceJ2000();
        meanAnomaly = glm::radians(j2000MeanAnomDeg) + meanMotion * (float)(d * 86400.0);

        auto sv = makeSphere(120.0f, 12, 12);
        bodyVerts = sv.size() / 3;
        GLuint vbo;
        bodyVAO = uploadMesh(sv, vbo);

        glGenVertexArrays(1, &tailVAO); glGenBuffers(1, &tailVBO);
        glBindVertexArray(tailVAO); glBindBuffer(GL_ARRAY_BUFFER, tailVBO);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
        glEnableVertexAttribArray(0);
    }

    glm::vec3 computePos() {
        float E  = solveKepler(meanAnomaly, ecc);
        float nu = 2.0f * atan2f(sqrtf(1 + ecc) * sinf(E / 2.0f),
                                  sqrtf(1 - ecc) * cosf(E / 2.0f));
        float r  = a * (1.0f - ecc * cosf(E));
        float xo = r * cosf(nu), zo = r * sinf(nu);
        float w = argPeri, Om = ascNode, ii = incl;
        float x = ( cosf(Om)*cosf(w) - sinf(Om)*sinf(w)*cosf(ii))*xo
                + (-cosf(Om)*sinf(w) - sinf(Om)*cosf(w)*cosf(ii))*zo;
        float y = sinf(ii)*sinf(w)*xo + sinf(ii)*cosf(w)*zo;
        float z = ( sinf(Om)*cosf(w) + cosf(Om)*sinf(w)*cosf(ii))*xo
                + (-sinf(Om)*sinf(w) + cosf(Om)*cosf(w)*cosf(ii))*zo;
        return {x, y, z};
    }

    void update(float sp, float dt) {
        meanAnomaly += meanMotion * sp * dt;
        worldPos = computePos();
    }

    void drawTail(GLint uModel, GLint uColor, GLint uMarker, GLint uPointSz) {
        float distAU  = glm::length(worldPos) / AU_TO_SIM;
        float tailLen = glm::clamp(AU_TO_SIM * 1.5f / (distAU * distAU),
                                    500.0f, AU_TO_SIM * 3.0f);

        glm::vec3 dir   = glm::normalize(worldPos);
        glm::vec3 perp  = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0)));
        if (glm::length(perp) < 0.01f)
            perp = glm::normalize(glm::cross(dir, glm::vec3(1, 0, 0)));
        glm::vec3 perp2 = glm::cross(dir, perp);

        const int batches = 5, ptsPerBatch = 80;
        for (int b = 0; b < batches; b++) {
            float t0    = (float)b / batches;
            float t1    = (float)(b + 1) / batches;
            float alpha = 0.6f * (1.0f - t0);

            std::vector<float> pts;
            srand(b * 1337);
            for (int i = 0; i < ptsPerBatch; i++) {
                float t      = t0 + ((float)rand() / RAND_MAX) * (t1 - t0);
                float spread = tailLen * t * 0.06f;
                float angle  = ((float)rand() / RAND_MAX) * 2.0f * (float)M_PI;
                glm::vec3 p  = worldPos
                             + dir    * (tailLen * t)
                             + perp   * spread * cosf(angle)
                             + perp2  * spread * sinf(angle);
                pts.push_back(p.x); pts.push_back(p.y); pts.push_back(p.z);
            }

            glBindBuffer(GL_ARRAY_BUFFER, tailVBO);
            glBufferData(GL_ARRAY_BUFFER, pts.size() * sizeof(float),
                         pts.data(), GL_DYNAMIC_DRAW);

            glUniform1i(uMarker, 1);
            glUniform1f(uPointSz, 2.0f);
            glUniform4f(uColor, color.r, color.g, color.b, alpha);
            glm::mat4 id(1.0f);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(id));
            glBindVertexArray(tailVAO);
            glDrawArrays(GL_POINTS, 0, ptsPerBatch);
        }
        glUniform1i(uMarker, 0);
        glUniform1f(uPointSz, 1.0f);
    }
};

//main
int main() {
    glfwInit();
    GLFWmonitor* mon = glfwGetPrimaryMonitor();
    const GLFWvidmode* mode = glfwGetVideoMode(mon);
    W = mode->width; H = mode->height;

    GLFWwindow* window = glfwCreateWindow(W, H, "Real-Time Solar System", nullptr, nullptr);
    glfwMakeContextCurrent(window);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetMouseButtonCallback(window, mouseButtonCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glewInit();
    curl_global_init(CURL_GLOBAL_ALL);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    GLuint shader = buildShader();
    std::vector<Body> bodies = loadConfig("config.txt");

    double daysSinceJ2000 = getDaysSinceJ2000();
    for (auto& b : bodies) {
        if (b.isSun) continue;
        b.orbitAngle = glm::radians(b.j2000Long)
                     + b.orbitSpeed * (float)(daysSinceJ2000 * 86400.0);
    }

    earthRotAngle = (float)computeGMST_rad(daysSinceJ2000) + EARTH_SYNC_OFFSET;

    float earthR = 200.0f;
    int   earthIdx = -1;
    for (int i = 0; i < (int)bodies.size(); ++i)
        if (bodies[i].name == "Earth") { earthR = bodies[i].visualRadius; earthIdx = i; break; }

    GLuint engVAO; GLuint engVBO_dummy;
    {
        auto m = makeSphere(earthR * 0.06f, 10, 10);
        engVAO = uploadMesh(m, engVBO_dummy);
    }
    size_t engVerts = makeSphere(earthR * 0.06f, 10, 10).size() / 3;

    SpacecraftManager scMgr;
    scMgr.init();
    scMgr.startThread();

    Belt kuiperBelt;
    kuiperBelt.init(30.0f, 50.0f, 2000,  5.0f, 222);

    //resonant groups
    float jupiterAngle = 0;
    for (auto& b : bodies) if (b.name == "Jupiter") jupiterAngle = b.orbitAngle;

    ResonantGroup hildas, greeks, trojans;
    hildas.initHildas(1000, 333);
    greeks.initTrojans(true, 800, 444);  // L4
    trojans.initTrojans(false, 800, 555); // L5

    Comet halley;
    halley.init("Halley", 17.8f, 0.967f, 162.3f, 111.3f, 58.4f, 75.3f, 38.0f,
                glm::vec4(0.7f, 0.9f, 1.0f, 1.0f));

    GLuint lineVAO, lineVBO;
    glGenVertexArrays(1, &lineVAO); glGenBuffers(1, &lineVBO);
    glBindVertexArray(lineVAO); glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    GLuint termVAO, termVBO;
    glGenVertexArrays(1, &termVAO); glGenBuffers(1, &termVBO);
    glBindVertexArray(termVAO); glBindBuffer(GL_ARRAY_BUFFER, termVBO);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3*sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    GLint uModel   = glGetUniformLocation(shader, "model");
    GLint uView    = glGetUniformLocation(shader, "view");
    GLint uProj    = glGetUniformLocation(shader, "projection");
    GLint uColor   = glGetUniformLocation(shader, "objectColor");
    GLint uSun     = glGetUniformLocation(shader, "isSun");
    GLint uRing    = glGetUniformLocation(shader, "isRing");
    GLint uOrbit   = glGetUniformLocation(shader, "isOrbit");
    GLint uMarker  = glGetUniformLocation(shader, "isMarker");
    GLint uLight   = glGetUniformLocation(shader, "lightPos");
    GLint uPointSz = glGetUniformLocation(shader, "pointSize");

    while (!glfwWindowShouldClose(window)) {
        float now = (float)glfwGetTime();
        deltaTime = now - lastFrame; lastFrame = now;
        processKeys(window);

        for (auto& b : bodies) {
            if (b.isSun) { b.worldPos = glm::vec3(0); continue; }
            b.orbitAngle += b.orbitSpeed * simSpeed * deltaTime;
            float incl = glm::radians(b.orbitInclination);
            glm::vec3 local(b.orbitRadius * cosf(b.orbitAngle),
                            b.orbitRadius * sinf(b.orbitAngle) * sinf(incl),
                            b.orbitRadius * sinf(b.orbitAngle) * cosf(incl));
            b.worldPos = (b.parentIdx >= 0)
                       ? bodies[b.parentIdx].worldPos + local
                       : local;
            if (b.name == "Jupiter") jupiterAngle = b.orbitAngle;
        }

        earthRotAngle += EARTH_ROT_SPEED * simSpeed * deltaTime;

        kuiperBelt.update(simSpeed, deltaTime);
        hildas.updateHildas(jupiterAngle, simSpeed, deltaTime);
        greeks.updateTrojans(jupiterAngle, simSpeed, deltaTime);
        trojans.updateTrojans(jupiterAngle, simSpeed, deltaTime);
        halley.update(simSpeed, deltaTime);

        glClearColor(0.0f, 0.0f, 0.01f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shader);

        glUniform3f(uLight, 0.0f, 0.0f, 0.0f);

        glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
        glm::mat4 proj = glm::perspective(glm::radians(45.0f), (float)W/H, 10.0f, 10000000.0f);
        glUniformMatrix4fv(uView, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(uProj, 1, GL_FALSE, glm::value_ptr(proj));

        if (triggerSelection) {
            triggerSelection = false;
            float bestDist = 1e20f;
            std::string bestName = "";
            for (const auto& b : bodies) {
                // 
		// broken as fuck                
		glm::vec3 toBody = b.worldPos - cameraPos;
                float dist = glm::length(toBody);
                glm::vec3 dir = glm::normalize(toBody);
                float dot = glm::dot(cameraFront, dir);
                
                // ill fix someday
                if (dot > 0.999f && dist < bestDist) {
                    bestDist = dist;
                    bestName = b.name;
                }
            }
            if (!bestName.empty()) {
                selectedBodyName = bestName;
                labelTimer = LABEL_DURATION;
                std::cout << "[Selection] Clicked on: " << bestName << "\n";
            }
        }

        if (labelTimer > 0) labelTimer -= deltaTime;

        glUniform1i(uSun, 0); glUniform1i(uRing, 0);
        glUniform1i(uOrbit, 0); glUniform1i(uMarker, 0);

        for (const auto& b : bodies) {
            glm::vec3 parentPos = (b.parentIdx >= 0) ? bodies[b.parentIdx].worldPos : glm::vec3(0);
            glUniform1i(uOrbit, 1);
            glUniform4f(uColor, b.color.r, b.color.g, b.color.b, 0.3f);
            glm::mat4 mOrbit = glm::translate(glm::mat4(1.0f), parentPos);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(mOrbit));
            glBindVertexArray(b.orbitVAO);
            glDrawArrays(GL_LINE_STRIP, 0, (GLsizei)b.orbitVertCount);
            glUniform1i(uOrbit, 0);

            glUniform1i(uSun, b.isSun);
            glUniform4f(uColor, b.color.r, b.color.g, b.color.b, b.color.a);
            glm::mat4 model = glm::translate(glm::mat4(1.0f), b.worldPos);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(model));
            glBindVertexArray(b.VAO);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)b.vertCount);

            if (b.hasRing) {
                glUniform1i(uRing, 1);
                glUniform4f(uColor, b.ringColor.r, b.ringColor.g, b.ringColor.b, b.ringColor.a);
                glBindVertexArray(b.ringVAO);
                glDrawArrays(GL_TRIANGLES, 0, (GLsizei)b.ringVertCount);
                glUniform1i(uRing, 0);
            }

            // draw guide lines 
	    if (b.orbitRadius > 1000000.0f) {
                glUniform1i(uOrbit, 1);
                glUniform4f(uColor, b.color.r, b.color.g, b.color.b, 0.4f);
                std::vector<float> line = { 0,0,0, b.worldPos.x, b.worldPos.y, b.worldPos.z };
                glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
                glBufferData(GL_ARRAY_BUFFER, line.size()*sizeof(float), line.data(), GL_DYNAMIC_DRAW);
                glm::mat4 id(1.0f);
                glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(id));
                glBindVertexArray(lineVAO);
                glDrawArrays(GL_LINES, 0, 2);
                glUniform1i(uOrbit, 0);
            }
        }

        if (earthIdx >= 0) {
            const auto& earth = bodies[earthIdx];
            glm::vec3 engPos = englandWorldPos(earth.worldPos, earthR);
            glUniform1i(uMarker, 1);
            glUniform4f(uColor, 1.0f, 0.0f, 0.0f, 1.0f);
            glm::mat4 mEng = glm::translate(glm::mat4(1.0f), engPos);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(mEng));
            glBindVertexArray(engVAO);
            glDrawArrays(GL_TRIANGLES, 0, (GLsizei)engVerts);

            glm::vec3 sunToEarth = glm::normalize(earth.worldPos); // sun is at (0,0,0)
            glm::vec3 up(0, 1, 0);
            glm::vec3 right = glm::normalize(glm::cross(up, sunToEarth));
            glm::vec3 trueUp = glm::cross(sunToEarth, right);

            std::vector<float> termPts;
            float rTerm = earthR * 1.05f;
            for (int i = 0; i <= 100; i++) {
                float a = (float)i / 100.0f * 2.0f * (float)M_PI;
                glm::vec3 p = right * cosf(a) * rTerm + trueUp * sinf(a) * rTerm;
                termPts.push_back(p.x + earth.worldPos.x);
                termPts.push_back(p.y + earth.worldPos.y);
                termPts.push_back(p.z + earth.worldPos.z);
            }
            glBindBuffer(GL_ARRAY_BUFFER, termVBO);
            glBufferData(GL_ARRAY_BUFFER, termPts.size() * sizeof(float), termPts.data(), GL_DYNAMIC_DRAW);
            glUniform4f(uColor, 1.0f, 1.0f, 0.0f, 0.6f);
	    glm::mat4 id(1.0f);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(id));
            glBindVertexArray(termVAO);
            glDrawArrays(GL_LINE_STRIP, 0, 101);

            glUniform1i(uMarker, 0);
        }

        kuiperBelt.draw(shader, uModel, uColor, uMarker, uPointSz, glm::vec4(0.4f, 0.5f, 0.7f, 0.6f), 1.2f);
        
        hildas.draw(shader, uModel, uColor, uMarker, uPointSz, glm::vec4(0.6f, 0.5f, 0.4f, 0.8f), 1.8f);
        greeks.draw(shader, uModel, uColor, uMarker, uPointSz, glm::vec4(0.6f, 0.5f, 0.4f, 0.8f), 2.0f);
        trojans.draw(shader, uModel, uColor, uMarker, uPointSz, glm::vec4(0.6f, 0.5f, 0.4f, 0.8f), 2.0f);

        glUniform1i(uMarker, 1);
        glUniform1f(uPointSz, 120.0f);
         glUniform4f(uColor, halley.color.r, halley.color.g, halley.color.b, 1.0f);
        glm::mat4 mHalley = glm::translate(glm::mat4(1.0f), halley.worldPos);
        glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(mHalley));
        glBindVertexArray(halley.bodyVAO);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)halley.bodyVerts);
        glUniform1i(uMarker, 0);



        {
            std::lock_guard<std::mutex> lk(scMgr.mtx);
            for (const auto& sc : scMgr.craft) {
                if (!sc.fetched) continue;
                glUniform1i(uMarker, 1);
                glUniform1f(uPointSz, 6.0f);
                glUniform4f(uColor, sc.color.r, sc.color.g, sc.color.b, 1.0f);
                glm::mat4 mSc = glm::translate(glm::mat4(1.0f), sc.simPos);
                glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(mSc));
                glBindVertexArray(sc.VAO);
                glDrawArrays(GL_POINTS, 0, 1);

                std::vector<float> line = { 0,0,0, sc.simPos.x, sc.simPos.y, sc.simPos.z };
                glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
                glBufferData(GL_ARRAY_BUFFER, line.size()*sizeof(float), line.data(), GL_DYNAMIC_DRAW);
                glUniform4f(uColor, sc.color.r, sc.color.g, sc.color.b, 0.2f);
                glm::mat4 id(1.0f);
                glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(id));
                glBindVertexArray(lineVAO);
                glDrawArrays(GL_LINES, 0, 2);
            }
        }

        //broken as hell :c
	if (labelTimer > 0) {
            glDisable(GL_DEPTH_TEST);
            glUniform1i(uMarker, 1);
            glUniform4f(uColor, 1.0f, 1.0f, 1.0f, 1.0f);
            glm::mat4 ortho = glm::ortho(0.0f, (float)W, 0.0f, (float)H);
            glm::mat4 mLabel = glm::translate(glm::mat4(1.0f), glm::vec3(W - 50.0f, H - 50.0f, 0.0f));
            glUniformMatrix4fv(uProj, 1, GL_FALSE, glm::value_ptr(ortho));
            glUniformMatrix4fv(uView, 1, GL_FALSE, glm::value_ptr(glm::mat4(1.0f)));
            glUniformMatrix4fv(uModel, 1, GL_FALSE, glm::value_ptr(mLabel));
            glUniform1f(uPointSz, 20.0f);
            glBindVertexArray(engVAO); 
            glDrawArrays(GL_POINTS, 0, 1);
            glEnable(GL_DEPTH_TEST);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    scMgr.stop();
    glfwTerminate();
    return 0;
}

