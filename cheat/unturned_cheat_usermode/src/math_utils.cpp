#include "../include/game_structs.h"
#include <cmath>

#define M_PI 3.14159265358979323846f

bool WorldToScreen(const Vector3& world, Vector2& screen, const ViewMatrix& viewMatrix, int screenWidth, int screenHeight) {
    const float* matrix = viewMatrix.matrix;
    
    
    float w = matrix[12] * world.x + matrix[13] * world.y + matrix[14] * world.z + matrix[15];
    
    if (w < 0.01f) {
        return false; 
    }
    
    float x = matrix[0] * world.x + matrix[1] * world.y + matrix[2] * world.z + matrix[3];
    float y = matrix[4] * world.x + matrix[5] * world.y + matrix[6] * world.z + matrix[7];
    
    
    float ndcX = x / w;
    float ndcY = y / w;
    
    screen.x = (screenWidth / 2.0f) + (ndcX * screenWidth / 2.0f);
    screen.y = (screenHeight / 2.0f) - (ndcY * screenHeight / 2.0f);
    
    return (screen.x >= 0 && screen.x <= screenWidth && screen.y >= 0 && screen.y <= screenHeight);
}

float GetDistance2D(const Vector2& a, const Vector2& b) {
    return a.Distance(b);
}

float GetDistance3D(const Vector3& a, const Vector3& b) {
    return a.Distance(b);
}

Vector3 CalcAngle(const Vector3& src, const Vector3& dst) {
    Vector3 delta = dst - src;
    
    float hyp = sqrtf(delta.x * delta.x + delta.y * delta.y);
    
    Vector3 angle;
    angle.x = atan2f(-delta.z, hyp) * (180.0f / M_PI); 
    angle.y = atan2f(delta.y, delta.x) * (180.0f / M_PI); 
    angle.z = 0.0f; 
    
    return angle;
}
