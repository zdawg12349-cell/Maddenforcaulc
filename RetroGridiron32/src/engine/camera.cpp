#include "camera.h"

void Camera::basis() {
    fwd = (target - eye).norm();
    Vec3f worldUp(0, 0, 1);
    right = fwd.cross(worldUp).norm();
    up = right.cross(fwd);
}

void Camera::setup(int viewport_w, int viewport_h) {
    vp_w = viewport_w; vp_h = viewport_h;
    basis();
    cx = vp_w * 0.5f;
    cy = vp_h * 0.5f;
    focal = cx / tanf(fov_deg * 0.5f * RG_PI / 180.0f);
    // world -> camera: rows = right, up, fwd ; translation = -R*eye
    const Vec3f* rows[3] = {&right, &up, &fwd};
    for (int i = 0; i < 3; i++) {
        view.m[i][0] = f2x(rows[i]->x);
        view.m[i][1] = f2x(rows[i]->y);
        view.m[i][2] = f2x(rows[i]->z);
        view.m[i][3] = f2x(-rows[i]->dot(eye));
    }
}

void CameraRig::update(CamMode mode, float dir, Vec3f f, Vec3f s, float dt, float zoom) {
    Vec3f eye, tgt;
    float fov = 64;
    switch (mode) {
    case CAM_QB:        // tight behind the quarterback, looking downfield
        eye = Vec3f(f.x - dir * 15.0f * zoom, f.y * 0.85f + 26.67f * 0.15f, 9.0f * zoom);
        tgt = Vec3f(f.x + dir * 14.0f, f.y * 0.7f + 26.67f * 0.3f, 0.0f);
        fov = 66;
        break;
    case CAM_RUN:       // follows the ball carrier
        eye = Vec3f(f.x - dir * 11.0f * zoom, f.y * 0.8f + 26.67f * 0.2f, 7.0f * zoom);
        tgt = Vec3f(f.x + dir * 8.0f, f.y, 0.5f);
        fov = 62;
        break;
    case CAM_DEFENSE:   // behind the defense facing the offense
        eye = Vec3f(f.x + dir * 17.0f * zoom, f.y * 0.8f + 26.67f * 0.2f, 10.0f * zoom);
        tgt = Vec3f(f.x - dir * 8.0f, f.y * 0.7f + 26.67f * 0.3f, 0.0f);
        fov = 66;
        break;
    case CAM_KICK:      // behind the kicker toward the posts / ball
        eye = Vec3f(f.x - dir * 12.0f, f.y, 5.5f);
        tgt = Vec3f(s.x, s.y, s.z * 0.5f + 2.0f);
        fov = 60;
        break;
    case CAM_OVERVIEW:
        eye = Vec3f(f.x - dir * 40.0f, 26.67f, 38.0f);
        tgt = Vec3f(f.x + dir * 15.0f, 26.67f, 0.0f);
        fov = 70;
        break;
    case CAM_SIDELINE:  // TV-style from the press box side
        eye = Vec3f(f.x, -24.0f * zoom, 17.0f * zoom);
        tgt = Vec3f(f.x, f.y * 0.5f + 13.0f, 0.0f);
        fov = 66;
        break;
    case CAM_MENU:
        eye = f; tgt = s; fov = 62;
        break;
    case CAM_BROADCAST:
    default:            // elevated, behind the offense; shows the whole formation
        eye = Vec3f(f.x - dir * 21.0f * zoom, f.y * 0.75f + 26.67f * 0.25f, 12.5f * zoom);
        tgt = Vec3f(f.x + dir * 11.0f, f.y * 0.6f + 26.67f * 0.4f, 0.0f);
        fov = 68;
        break;
    }
    if (snap) { eye_s = eye; tgt_s = tgt; snap = false; }
    float k = 1.0f - expf(-dt * 5.0f);
    eye_s = eye_s + (eye - eye_s) * k;
    tgt_s = tgt_s + (tgt - tgt_s) * k;
    cam.eye = eye_s;
    cam.target = tgt_s;
    cam.fov_deg = cam.fov_deg + (fov - cam.fov_deg) * k;
    cam.basis();
}
