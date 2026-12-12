// Camera: world (x = along field, y = across field, z = up; yards) to camera
// space (x right, y up, z forward) and perspective projection to 320x240.
#pragma once
#include "math3d.h"

struct Camera {
    Vec3f eye, target;
    float fov_deg;          // horizontal field of view
    // derived
    Vec3f right, up, fwd;
    float focal;            // pixels
    float cx, cy;
    int vp_w, vp_h;
    M34 view;               // fixed-point world->camera
    // right / up / fwd from eye and target. The game reads right and fwd to turn
    // the arrow keys into field directions, so the rig keeps them current
    // without waiting for a frame to be drawn.
    void basis();
    void setup(int viewport_w, int viewport_h);
    // float path (static geometry)
    Vec3f to_cam(const Vec3f& w) const {
        Vec3f d = w - eye;
        return Vec3f(d.dot(right), d.dot(up), d.dot(fwd));
    }
};

// Smoothly moving broadcast camera controller
enum CamMode { CAM_BROADCAST, CAM_QB, CAM_RUN, CAM_DEFENSE, CAM_KICK, CAM_OVERVIEW, CAM_SIDELINE, CAM_MENU };

struct CameraRig {
    Camera cam;
    Vec3f eye_s, tgt_s;     // smoothed
    bool snap;
    CameraRig() : snap(true) { cam.fov_deg = 64; }
    // dir: +1/-1 offense direction along x. focus: point of interest.
    void update(CamMode mode, float dir, Vec3f focus, Vec3f secondary, float dt, float zoom = 1.0f);
};
