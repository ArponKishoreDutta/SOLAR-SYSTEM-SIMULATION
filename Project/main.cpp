

#include <GL/gl.h>
#include <GL/glu.h>
#include <GL/glut.h>
#include <cmath>
#include <vector>
#include <string>
#include <iostream>
#include <cstdlib>
#include <ctime>

class SolarSystem {
private:
    // Planet structure - stores all properties of a celestial body
    struct Planet {
        std::string name;      // Name of the planet
        float radius;          // Relative size of the planet
        float orbitRadius;     // Distance from the sun
        float orbitSpeed;      // Speed of revolution around sun
        float selfSpeed;       // Speed of rotation around own axis
        float r, g, b;         // Color components (RGB)
    };

    // Star structure for starfield background
    struct Star {
        float x, y, z;         // 3D position in space
        float brightness;      // Intensity of the star (0.0-1.0)
    };

    // 3D Transformation class for handling elliptical orbits and planet positioning
    class Transform3D {
    private:
        float matrix[16];      // 4x4 transformation matrix (column-major)

    public:
        Transform3D() { reset(); }

        // Initialize as identity matrix
        void reset() {
            for (int i = 0; i < 16; i++) matrix[i] = 0.0f;
            matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
        }

        // Add translation components to the transformation
        void translate(float tx, float ty, float tz) {
            matrix[12] += tx;
            matrix[13] += ty;
            matrix[14] += tz;
        }

        // Rotate around specified axis by given angle (degrees)
        void rotate(float angle, float ax, float ay, float az) {
            float rad = angle * M_PI / 180.0f;  // Convert to radians
            float c = cos(rad);
            float s = sin(rad);
            float len = sqrt(ax*ax + ay*ay + az*az);
            if (len > 0) { ax /= len; ay /= len; az /= len; }  // Normalize axis

            // Create rotation matrix using Rodrigues' rotation formula
            float r[16] = {
                c + ax*ax*(1-c),     ax*ay*(1-c) - az*s, ax*az*(1-c) + ay*s, 0,
                ay*ax*(1-c) + az*s, c + ay*ay*(1-c),     ay*az*(1-c) - ax*s, 0,
                az*ax*(1-c) - ay*s, az*ay*(1-c) + ax*s, c + az*az*(1-c),     0,
                0, 0, 0, 1
            };
            multiplyMatrix(r);  // Combine with current transformation
        }

        // Scale transformation along each axis
        void scale(float sx, float sy, float sz) {
            matrix[0] *= sx;  matrix[1] *= sx;  matrix[2] *= sx;
            matrix[4] *= sy;  matrix[5] *= sy;  matrix[6] *= sy;
            matrix[8] *= sz;  matrix[9] *= sz;  matrix[10] *= sz;
        }

        // Apply transformation to a 3D point
        void transformPoint(float &x, float &y, float &z) {
            float newX = matrix[0]*x + matrix[4]*y + matrix[8]*z + matrix[12];
            float newY = matrix[1]*x + matrix[5]*y + matrix[9]*z + matrix[13];
            float newZ = matrix[2]*x + matrix[6]*y + matrix[10]*z + matrix[14];
            x = newX; y = newY; z = newZ;
        }

        // Get raw matrix data for OpenGL
        const float* getMatrix() const { return matrix; }

    private:
        // Multiply current matrix with another matrix
        void multiplyMatrix(float other[16]) {
            float result[16];
            for (int i = 0; i < 4; ++i) {
                for (int j = 0; j < 4; ++j) {
                    result[i*4+j] = 0;
                    for (int k = 0; k < 4; ++k) {
                        result[i*4+j] += matrix[i*4+k] * other[k*4+j];
                    }
                }
            }
            for (int i = 0; i < 16; i++) matrix[i] = result[i];
        }
    };

    // Solar system data containers
    std::vector<Planet> planets;  // All planets in the system
    std::vector<Star> stars;      // Background stars

    // Simulation state flags and variables
    bool paused;                  // Whether simulation is paused
    float speedFactor;            // Time multiplier for speed control
    bool showOrbits;              // Toggle orbit visualization
    bool autoRotateCamera;        // Automatic camera rotation
    bool showCross;               // Show coordinate cross
    bool showGrid;                // Show reference grid
    bool showStars;               // Show background stars

    // Time tracking for smooth animation
    double lastTime;              // Last frame time
    double simTime;               // Accumulated simulation time

    // Camera control variables (spherical coordinates)
    float camYaw;                 // Horizontal rotation angle
    float camPitch;               // Vertical rotation angle
    float camDistance;            // Distance from center

    // Mouse interaction state
    bool dragging;                // Whether mouse is being dragged
    int lastMouseX, lastMouseY;   // Previous mouse position

    // Rendering resources
    GLUquadric* quad;             // GLU quadric object for sphere drawing
    int winWidth, winHeight;      // Window dimensions

    // Static instance for GLUT callback access
    static SolarSystem* instance;

public:
    SolarSystem() {
        // Initialize planet data with realistic relative properties
        planets = {
            // Name      Radius OrbitRad OrbitSpd SelfSpd  Color(RGB)
            {"Mercury", 2.3f,  4.0f, 47.4f, 10.0f, 0.7f, 0.7f, 0.7f},  // Gray, fast orbit
            {"Venus",   5.75f, 7.0f, 35.0f, -6.5f, 0.9f, 0.7f, 0.4f},  // Yellowish, retrograde rotation
            {"Earth",   6.0f,  10.0f,29.8f, 15.0f, 0.2f, 0.5f, 1.0f},  // Blue, moderate speed
            {"Mars",    3.65f, 13.0f,24.1f, 13.0f, 1.0f, 0.3f, 0.3f},  // Red, slower orbit
            {"Jupiter", 11.2f, 17.0f,13.1f, 30.0f, 0.9f, 0.6f, 0.4f},  // Large, orange-brown
            {"Saturn",  9.45f, 22.0f,9.7f,  22.0f, 0.9f, 0.8f, 0.5f},  // Golden yellow
            {"Uranus",  7.0f,  27.0f,6.8f,  18.0f, 0.6f, 0.9f, 0.9f},  // Cyan, tilted orbit
            {"Neptune", 6.9f,  32.0f,5.4f,  16.0f, 0.3f, 0.5f, 0.9f}   // Blue, slowest orbit
        };

        // Initialize simulation state to default values
        paused = false;
        speedFactor = 1.0f;
        showOrbits = true;
        autoRotateCamera = false;
        showCross = true;
        showGrid = false;
        showStars = true;

        // Initialize time tracking
        lastTime = 0.0;
        simTime = 0.0;

        // Initialize camera to a nice viewing angle
        camYaw = 20.0f;
        camPitch = 15.0f;
        camDistance = 70.0f;

        // Initialize mouse state
        dragging = false;
        lastMouseX = lastMouseY = 0;

        // Initialize rendering parameters
        quad = nullptr;
        winWidth = 1200;
        winHeight = 800;

        instance = this;  // Set static instance for callbacks
    }

    ~SolarSystem() {
        cleanup();  // Release OpenGL resources
    }

    // Main initialization function
    void initialize(int argc, char** argv) {
        // Initialize GLUT window system
        glutInit(&argc, argv);
        glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);  // Double buffering, RGB color, depth buffer
        glutInitWindowSize(winWidth, winHeight);
        glutCreateWindow("Solar System Simulation");

        // Initialize OpenGL state
        initGL();

        // Set up GLUT callback functions
        setupCallbacks();

        // Display control instructions
        printControls();

        // Initialize time tracking
        lastTime = glutGet(GLUT_ELAPSED_TIME) / 1000.0;
    }

    // Start the main loop
    void run() {
        glutMainLoop();  // Enters GLUT event processing loop
    }

private:
    // Initialize OpenGL rendering state
    void initGL() {
        glEnable(GL_DEPTH_TEST);    // Enable depth testing for 3D
        glShadeModel(GL_SMOOTH);    // Smooth shading
        glEnable(GL_CULL_FACE);     // Backface culling for performance
        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);  // Dark blue-black background

        // Create quadric object for sphere rendering
        quad = gluNewQuadric();
        gluQuadricNormals(quad, GLU_SMOOTH);  // Generate smooth normals

        // Set up lighting and generate starfield
        setupLighting();
        generateStars(800, 250.0f);  // 800 stars spread over 250 units
    }

    // Clean up allocated resources
    void cleanup() {
        if (quad) {
            gluDeleteQuadric(quad);  // Free quadric object
            quad = nullptr;
        }
    }

    // Register GLUT callback functions
    void setupCallbacks() {
        glutDisplayFunc(displayCallback);      // Rendering callback
        glutReshapeFunc(reshapeCallback);      // Window resize callback
        glutKeyboardFunc(keyboardCallback);    // Keyboard input
        glutMouseFunc(mouseCallback);          // Mouse button events
        glutMotionFunc(motionCallback);        // Mouse drag events
        glutIdleFunc(idleCallback);            // Background processing
    }

    // Print control instructions to console
    void printControls() {
        std::cout << "=== Solar System Simulation Controls ===\n";
        std::cout << "Camera:\n";
        std::cout << "  Mouse drag: Rotate camera\n";
        std::cout << "  Mouse wheel: Zoom in/out\n";
        std::cout << "  a: Toggle auto-rotate camera\n";
        std::cout << "\nSimulation:\n";
        std::cout << "  Space: Pause/Play\n";
        std::cout << "  +/-: Speed up/down\n";
        std::cout << "  r: Reset simulation\n";
        std::cout << "\nDisplay:\n";
        std::cout << "  o: Toggle orbits\n";
        std::cout << "  x: Toggle crosshair\n";
        std::cout << "  g: Toggle grid\n";
        std::cout << "  s: Toggle stars\n";
        std::cout << "  ESC: Exit\n";
    }

    // Generate random starfield for background
    void generateStars(int count, float spread) {
        stars.clear();
        stars.reserve(count);
        srand((unsigned)time(nullptr));  // Seed random number generator

        for (int i = 0; i < count; ++i) {
            // Random position within spread volume
            float x = ((float)rand() / RAND_MAX) * 2.0f * spread - spread;
            float y = ((float)rand() / RAND_MAX) * 2.0f * spread - spread;
            float z = ((float)rand() / RAND_MAX) * 2.0f * spread - spread;
            // Random brightness between 0.6 and 1.0
            float b = 0.6f + ((float)rand() / RAND_MAX) * 0.4f;
            stars.push_back({x, y, z, b});
        }
    }

    // Draw the starfield background
    void drawStars() {
        if (!showStars || stars.empty()) return;

        glDisable(GL_LIGHTING);    // Stars are self-illuminated
        glPointSize(2.0f);         // Set star size
        glBegin(GL_POINTS);
        for (const auto &s : stars) {
            // Set color based on brightness
            glColor3f(s.brightness, s.brightness, s.brightness);
            glVertex3f(s.x, s.y, s.z);
        }
        glEnd();
        glEnable(GL_LIGHTING);     // Re-enable lighting for other objects
    }

    // Set up OpenGL lighting for the scene
    void setupLighting() {
        glEnable(GL_LIGHTING);     // Enable lighting calculations
        glEnable(GL_NORMALIZE);    // Automatically normalize normals

        // Configure light source (the Sun)
        GLfloat sunPos[] = {0.0f, 0.0f, 0.0f, 1.0f};        // Position at origin
        GLfloat sunAmbient[] = {0.05f, 0.05f, 0.05f, 1.0f}; // Low ambient light
        GLfloat sunDiffuse[] = {1.0f, 1.0f, 0.9f, 1.0f};    // Bright yellowish light
        GLfloat sunSpecular[] = {1.0f, 1.0f, 0.9f, 1.0f};   // Specular highlights

        glLightfv(GL_LIGHT0, GL_POSITION, sunPos);
        glLightfv(GL_LIGHT0, GL_AMBIENT, sunAmbient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, sunDiffuse);
        glLightfv(GL_LIGHT0, GL_SPECULAR, sunSpecular);
        glEnable(GL_LIGHT0);  // Enable light source 0

        // Set material properties for all objects
        GLfloat matSpecular[] = {0.8f, 0.8f, 0.8f, 1.0f};  // Reflective surface
        GLfloat matShininess[] = {32.0f};                   // Shininess exponent
        glMaterialfv(GL_FRONT, GL_SPECULAR, matSpecular);
        glMaterialfv(GL_FRONT, GL_SHININESS, matShininess);
    }

    // Draw a circular orbit path
    void drawOrbitCircle(float radius) {
        const int segments = 128;  // Number of line segments for smooth circle
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < segments; ++i) {
            float theta = 2.0f * M_PI * i / segments;  // Angle around circle
            float x = radius * cosf(theta);
            float z = radius * sinf(theta);
            glVertex3f(x, 0.0f, z);
        }
        glEnd();
    }

    // Draw coordinate cross at origin
    void drawCross(float halfLength = 20.0f) {
        glDisable(GL_LIGHTING);  // Cross is unlit
        glBegin(GL_LINES);
        // X-axis (red-ish, but drawn in white)
        glVertex3f(-halfLength, 0.0f, 0.0f);
        glVertex3f(halfLength, 0.0f, 0.0f);
        // Y-axis (green-ish, but drawn in white)
        glVertex3f(0.0f, -halfLength, 0.0f);
        glVertex3f(0.0f, halfLength, 0.0f);
        glEnd();
        glEnable(GL_LIGHTING);
    }

    // Draw reference grid on XZ plane
    void drawGrid(int size = 50, int step = 5) {
        glDisable(GL_LIGHTING);
        glBegin(GL_LINES);
        for (int i = -size; i <= size; i += step) {
            // Lines parallel to X-axis
            glVertex3f(-size, 0.0f, (float)i);
            glVertex3f(size, 0.0f, (float)i);
            // Lines parallel to Z-axis
            glVertex3f((float)i, 0.0f, -size);
            glVertex3f((float)i, 0.0f, size);
        }
        glEnd();
        glEnable(GL_LIGHTING);
    }

    // Draw the Sun at the center
    void drawSun() {
        glPushMatrix();  // Save current transformation state

        // Sun material properties - emits its own light
        GLfloat sunEmissive[] = {1.0f, 0.9f, 0.2f, 1.0f};  // Yellow emission
        GLfloat sunAmbient[] = {0.2f, 0.15f, 0.05f, 1.0f};  // Warm ambient
        GLfloat sunDiffuse[] = {1.0f, 0.9f, 0.2f, 1.0f};    // Yellow diffuse
        GLfloat noSpec[] = {0.0f, 0.0f, 0.0f, 1.0f};        // No specular (sun is diffuse)

        glMaterialfv(GL_FRONT, GL_EMISSION, sunEmissive);  // Self-illuminated
        glMaterialfv(GL_FRONT, GL_AMBIENT, sunAmbient);
        glMaterialfv(GL_FRONT, GL_DIFFUSE, sunDiffuse);
        glMaterialfv(GL_FRONT, GL_SPECULAR, noSpec);

        // Draw sphere with radius 3.0
        gluSphere(quad, 3.0f, 36, 36);

        // Reset emission for other objects
        GLfloat zeroEmission[] = {0,0,0,1};
        glMaterialfv(GL_FRONT, GL_EMISSION, zeroEmission);

        glPopMatrix();  // Restore transformation state
    }

    // Draw a planet with its current position and rotation
    void drawPlanet(const Planet &p, double orbitAngleDeg, double selfAngleDeg) {
        glPushMatrix();  // Save transformation state

        // Create transformation for elliptical orbit
        Transform3D transform;

        // Set orbital eccentricity (how elliptical the orbit is)
        float eccentricity = 0.0f;
        if (p.name == "Mercury") eccentricity = 0.2f;    // Mercury has eccentric orbit
        else if (p.name == "Mars") eccentricity = 0.1f;  // Mars somewhat eccentric
        else if (p.name == "Jupiter") eccentricity = 0.05f; // Jupiter nearly circular

        // Calculate elliptical orbit position
        float orbitAngleRad = (float)(orbitAngleDeg * M_PI/180.0);
        float radiusX = p.orbitRadius * (1.0f - eccentricity);  // Semi-major axis
        float radiusZ = p.orbitRadius * sqrt(1.0f - eccentricity*eccentricity); // Semi-minor axis

        // Apply orbital tilt (inclination)
        float orbitTilt = 0.0f;
        if (p.name == "Uranus") orbitTilt = 15.0f;   // Uranus has tilted orbit
        else if (p.name == "Venus") orbitTilt = 3.0f; // Venus slight tilt

        if (orbitTilt != 0.0f) {
            transform.rotate(orbitTilt, 0.0f, 0.0f, 1.0f);  // Rotate orbit plane
        }

        // Calculate position on elliptical orbit
        float x = radiusX * cosf(orbitAngleRad);
        float z = radiusZ * sinf(orbitAngleRad);
        transform.translate(x, 0.0f, z);  // Move to orbit position

        // Apply transformation to OpenGL
        glMultMatrixf(transform.getMatrix());

        // Rotate planet around its own axis
        glRotatef((float)selfAngleDeg, 0.0f, 1.0f, 0.0f);

        // Set planet material properties
        GLfloat ambient[] = {0.05f*p.r, 0.05f*p.g, 0.05f*p.b, 1.0f};  // Scaled ambient
        GLfloat diffuse[] = {p.r, p.g, p.b, 1.0f};                    // Planet color

        glMaterialfv(GL_FRONT, GL_AMBIENT, ambient);
        glMaterialfv(GL_FRONT, GL_DIFFUSE, diffuse);

        // Draw the planet sphere
        float drawRadius = p.radius * 0.25f;  // Scale down for visualization
        gluSphere(quad, drawRadius, 28, 28);  // Medium resolution sphere

        glPopMatrix();  // Restore transformation state
    }

    // Utility function to draw text strings
    void drawString(const std::string &s) {
        for (char c : s) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, c);
    }

    // Draw Heads-Up Display with simulation info
    void drawHUD() {
        // Switch to 2D orthographic projection for HUD
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();  // Save 3D projection
        glLoadIdentity();
        gluOrtho2D(0, winWidth, 0, winHeight);  // 2D coordinate system

        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();  // Save 3D modelview
        glLoadIdentity(); // Reset to identity

        glDisable(GL_LIGHTING);  // HUD is unlit
        glColor3f(1.0f, 1.0f, 1.0f);  // White text

        int y = winHeight - 20;  // Start from top

        // Draw control instructions
        std::string s = "Space: Pause/Play | +/- Speed | r Reset | o Orbits | a Auto-Rotate";
        glRasterPos2i(10, y);
        drawString(s);

        // Draw simulation status
        y -= 18;
        std::string speedStr = std::to_string(speedFactor);
        speedStr = speedStr.substr(0, speedStr.find(".") + 2);  // Format to 1 decimal
        std::string s2 = "x: Cross | g: Grid | s: Stars | Speed: " +
                        speedStr + " | Time: " + std::to_string((int)simTime) + "s";
        glRasterPos2i(10, y);
        drawString(s2);

        // Draw planet list
        y -= 22;
        glRasterPos2i(10, y);
        drawString("Planets:");
        y -= 16;

        for (size_t i = 0; i < planets.size(); ++i) {
            std::string p = planets[i].name ;
            glRasterPos2i(12, y);
            drawString(p);
            y -= 14;
        }

        glEnable(GL_LIGHTING);  // Re-enable lighting

        // Restore 3D matrices
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    }

    // Main rendering function
    void display() {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);  // Clear buffers

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();  // Reset modelview matrix

        // Calculate camera position using spherical coordinates
        float yawRad = camYaw * (M_PI/180.0f);
        float pitchRad = camPitch * (M_PI/180.0f);
        float cx = camDistance * cosf(pitchRad) * sinf(yawRad);
        float cy = camDistance * sinf(pitchRad);
        float cz = camDistance * cosf(pitchRad) * cosf(yawRad);

        // Set camera to look at origin
        gluLookAt(cx, cy, cz, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);

        // Draw scene components
        drawStars();        // Background stars
        setupLighting();    // Ensure lighting is set up

        // Draw coordinate axes
        glDisable(GL_LIGHTING);
        glBegin(GL_LINES);
        glColor3f(0.2f, 0.2f, 0.2f);  // Dark gray axes
        glVertex3f(-50,0,0); glVertex3f(50,0,0);  // X-axis
        glVertex3f(0,-50,0); glVertex3f(0,50,0);  // Y-axis
        glVertex3f(0,0,-50); glVertex3f(0,0,50);  // Z-axis
        glEnd();
        glEnable(GL_LIGHTING);

        // Draw optional grid
        if (showGrid) {
            glColor3f(0.35f, 0.35f, 0.35f);
            drawGrid(60, 5);
        }

        // Draw optional coordinate cross
        if (showCross) {
            glColor3f(1.0f, 1.0f, 1.0f);
            drawCross(20.0f);
        }

        // Draw orbit paths if enabled
        if (showOrbits) {
            glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT);  // Save state
            glDisable(GL_LIGHTING);
            glColor3f(0.6f, 0.6f, 0.6f);  // Light gray orbits
            for (auto &p : planets) drawOrbitCircle(p.orbitRadius);
            glEnable(GL_LIGHTING);
            glPopAttrib();  // Restore state
        }

        // Draw celestial bodies
        drawSun();  // Central sun

        // Draw all planets with current positions
        for (size_t i = 0; i < planets.size(); ++i) {
            const Planet &p = planets[i];
            // Calculate current angles based on simulation time
            double orbitAngle = simTime * p.orbitSpeed * speedFactor;
            double selfAngle = simTime * p.selfSpeed * speedFactor;
            drawPlanet(p, orbitAngle, selfAngle);
        }

        // Draw HUD overlay
        drawHUD();

        glutSwapBuffers();  // Swap front and back buffers
    }

    // Handle window resize
    void reshape(int w, int h) {
        winWidth = w;
        winHeight = h;
        glViewport(0, 0, w, h);  // Set viewport to entire window

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        float aspect = (h==0) ? 1.0f : (float)w/(float)h;  // Avoid division by zero
        gluPerspective(45.0f, aspect, 0.1f, 1000.0f);     // Perspective projection

        glMatrixMode(GL_MODELVIEW);
    }

    // Handle keyboard input
    void keyboard(unsigned char key, int x, int y) {
        switch (key) {
            case 27: exit(0); break;  // ESC key - exit
            case ' ': paused = !paused; break;  // Space - toggle pause
            case '+': case '=':  // Increase speed
                speedFactor *= 1.25f;
                if (speedFactor > 100.0f) speedFactor = 100.0f;  // Clamp maximum
                break;
            case '-': case '_':  // Decrease speed
                speedFactor /= 1.25f;
                if (speedFactor < 0.01f) speedFactor = 0.01f;  // Clamp minimum
                break;
            case 'r': case 'R':  // Reset simulation
                simTime = 0.0;
                speedFactor = 1.0f;
                camYaw = 20.0f;
                camPitch = 15.0f;
                camDistance = 70.0f;
                paused = false;
                break;
            case 'o': case 'O': showOrbits = !showOrbits; break;    // Toggle orbits
            case 'a': case 'A': autoRotateCamera = !autoRotateCamera; break; // Toggle auto-rotate
            case 'x': case 'X': showCross = !showCross; break;      // Toggle cross
            case 'g': case 'G': showGrid = !showGrid; break;        // Toggle grid
            case 's': case 'S': showStars = !showStars; break;      // Toggle stars
        }
        glutPostRedisplay();  // Request redraw
    }

    // Handle mouse button events
    void mouseButton(int button, int state, int x, int y) {
        if (button == GLUT_LEFT_BUTTON) {
            if (state == GLUT_DOWN) {
                dragging = true;      // Start dragging
                lastMouseX = x;
                lastMouseY = y;
            } else {
                dragging = false;     // Stop dragging
            }
        }
        // Mouse wheel for zoom (button 3=scroll down, 4=scroll up)
        if (button == 3) {
            camDistance -= 3.0f;      // Zoom in
            if (camDistance < 10.0f) camDistance = 10.0f;  // Minimum distance
        } else if (button == 4) {
            camDistance += 3.0f;      // Zoom out
            if (camDistance > 400.0f) camDistance = 400.0f; // Maximum distance
        }
        glutPostRedisplay();
    }

    // Handle mouse drag motion
    void mouseMotion(int x, int y) {
        if (!dragging) return;

        // Calculate mouse movement delta
        int dx = x - lastMouseX;
        int dy = y - lastMouseY;
        lastMouseX = x;
        lastMouseY = y;

        float sensitivity = 0.3f;  // Rotation sensitivity
        camYaw += dx * sensitivity;    // Horizontal rotation
        camPitch -= dy * sensitivity;  // Vertical rotation

        // Clamp pitch to avoid flipping
        if (camPitch > 89.0f) camPitch = 89.0f;
        if (camPitch < -89.0f) camPitch = -89.0f;

        glutPostRedisplay();
    }

    // Idle function for background processing and animation
    void idle() {
        // Calculate time delta since last frame
        double current = glutGet(GLUT_ELAPSED_TIME) / 1000.0;
        if (lastTime == 0.0) lastTime = current;
        double dt = current - lastTime;
        lastTime = current;

        // Update simulation time if not paused
        if (!paused) simTime += dt;

        // Auto-rotate camera if enabled
        if (autoRotateCamera && !dragging && !paused) camYaw += 10.0f * dt;

        glutPostRedisplay();  // Continuous animation
    }

    // Static callback functions that route to instance methods
    static void displayCallback() { instance->display(); }
    static void reshapeCallback(int w, int h) { instance->reshape(w, h); }
    static void keyboardCallback(unsigned char key, int x, int y) { instance->keyboard(key, x, y); }
    static void mouseCallback(int button, int state, int x, int y) { instance->mouseButton(button, state, x, y); }
    static void motionCallback(int x, int y) { instance->mouseMotion(x, y); }
    static void idleCallback() { instance->idle(); }
};

// Initialize static member variable
SolarSystem* SolarSystem::instance = nullptr;

// Main entry point
int main(int argc, char** argv) {
    // Create solar system instance
    SolarSystem solarSystem;

    // Initialize and run simulation
    solarSystem.initialize(argc, argv);
    solarSystem.run();

    return 0;
}
