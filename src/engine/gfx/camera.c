#include "common.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/lights.h"
#include "engine/gfx/ordering_table.h"
#include "engine/math/block_copy.h"
#include "engine/math/divide.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/system/memory.h"

extern u32 D_8011A2D0;
extern u32 D_8011A2D4;
extern u32 D_8011A2D8;
extern u32 D_8011A2DC;
extern u32 D_8011A2E0;
extern u32 D_8011A2E4;
extern u32 D_8011A2EC;
extern u32 D_8011A2F0;
extern u32 D_8011A2F4;
extern u32 D_8011A2F8;

extern VECTOR D_8005FD0C;
extern VECTOR D_8005FD1C;
extern VECTOR D_8005FD2C;

#include "inline_c.h"
#include "stdio.h"
#include "gte.h"
#include "vtable.h"

#define gte_setOffsetX(x) __asm__ volatile("ctc2 %0, $24" : : "r"(x))
#define gte_setOffsetY(y) __asm__ volatile("ctc2 %0, $25" : : "r"(y))

/* the field of view a new camera starts with: about 30 degrees, ONE being a
 * full turn */
#define CAMERA_DEFAULT_FOV 0x155

/* Builds a camera with an ordering table of 1 << length slots, and lights and
 * a projection of its own. */
Camera *cameraInit(Camera *this, s32 length) {
    orderingTableInit(&this->ot, -(1 << length));
    this->zShift = CAMERA_DEPTH_SHIFT - length;
    this->owner = 1;
    this->view = operatorNew(sizeof(CameraView));
    this->lights = operatorNew(sizeof(Lights));
    this->gsot.length = length;
    this->view->fov = CAMERA_DEFAULT_FOV;
    return this;
}

/* Builds a camera with an ordering table of 1 << length slots that shares the
 * lights and the projection of other. */
Camera *cameraInitShared(Camera *this, s32 length, Camera *other) {
    orderingTableInit(&this->ot, -(1 << length));
    this->zShift = CAMERA_DEPTH_SHIFT - length;
    this->owner = 0;
    this->view = other->view;
    this->lights = other->lights;
    this->gsot.length = length;
    return this;
}

/* Destroys the camera. */
void cameraDestroy(Camera *this, s32 flags) {
    if (this->owner) {
        operatorDelete(this->view);
        operatorDelete(this->lights);
    }
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* cameraReset, cameraSetLightColor2, cameraSetLightDirection0,
 * cameraSetLightDirection1, cameraSetLightDirection2 and cameraApplyLights
 * copy a MATRIX as a block move (four loads then four stores), which GCC
 * 2.95.2 does not emit for 32 bytes (see "Block moves" in TODO.md). */

/* Puts the camera back to its defaults: a 320x240 screen in 4:3, the
 * nearest near plane, the far plane at 0x3200, a view from the eye at
 * z = -projection and the default lights, whose light matrix it copies to
 * the scratchpad. Also zeroes D_8011A2D0 to D_8011A2F8. */
void cameraReset(Camera *this) {
    MATRIX view;

    cameraSetScreen(this, 0x140, 0xF0, 4, 3);
    cameraSetNear(this, 0);
    cameraSetFar(this, 0x3200);
    D_8005FD0C.vz = -cameraGetProjection(this);
    matrixInitLookAt(&view, &D_8005FD0C, &D_8005FD1C, &D_8005FD2C);
    cameraSetView(this, &view);
    lightsReset(this->lights);
    copy32BytesFixed(SCRATCH_LIGHT_MATRIX, this->lights);
    D_8011A2EC = 0;
    D_8011A2D8 = 0;
    D_8011A2DC = 0;
    D_8011A2D4 = 0;
    D_8011A2E4 = 0;
    D_8011A2D0 = 0;
    D_8011A2F8 = 0;
    D_8011A2E0 = 0;
    D_8011A2F4 = 0;
    D_8011A2F0 = 0;
}

/* Sets the color of light 0. */
void cameraSetLightColor0(Camera *this, const VECTOR *color) {
    lightsSetColor0(this->lights, color);
}

/* Sets the color of light 1. */
void cameraSetLightColor1(Camera *this, const VECTOR *color) {
    lightsSetColor1(this->lights, color);
}

/* Sets the color of light 2, then copies the light matrix to the scratchpad
 * as the direction setters do (light 0 and 1's color setters don't). */
void cameraSetLightColor2(Camera *this, const VECTOR *color) {
    lightsSetColor2(this->lights, color);
    copy32BytesFixed(SCRATCH_LIGHT_MATRIX, this->lights);
}

/* Sets the back color. */
void cameraSetBackColor(Camera *this, const VECTOR *color) {
    lightsSetBackColor(this->lights, color);
}

/* Points light 0 along direction and copies the light matrix to the
 * scratchpad. */
void cameraSetLightDirection0(Camera *this, const VECTOR *direction) {
    lightsSetDirection0(this->lights, direction);
    copy32BytesFixed(SCRATCH_LIGHT_MATRIX, this->lights);
}

/* Points light 1 along direction and copies the light matrix to the
 * scratchpad. */
void cameraSetLightDirection1(Camera *this, const VECTOR *direction) {
    lightsSetDirection1(this->lights, direction);
    copy32BytesFixed(SCRATCH_LIGHT_MATRIX, this->lights);
}

/* Points light 2 along direction and copies the light matrix to the
 * scratchpad. */
void cameraSetLightDirection2(Camera *this, const VECTOR *direction) {
    lightsSetDirection2(this->lights, direction);
    copy32BytesFixed(SCRATCH_LIGHT_MATRIX, this->lights);
}

/* Hands the light colors to the GTE and copies the light matrix to the
 * scratchpad. */
void cameraApplyLights(Camera *this) {
    lightsSetGteColors(this->lights);
    copy32BytesFixed(SCRATCH_LIGHT_MATRIX, this->lights);
}

/* The lights of the camera. */
Lights *cameraGetLights(Camera *this) {
    return this->lights;
}

/* Sets the view matrix: keeps it, builds in the scratchpad the view scaled
 * for the shape of a pixel (SCRATCH_VIEW_MATRIX), keeps its inverse's
 * rotation, and puts the frustum's planes in the world: turned by that
 * rotation, the sides through the eye, the near and the far plane through
 * the points near and far ahead of it. It copies MATRIXes with four loads
 * then four stores, as cameraReset does. */
void cameraSetView(Camera *this, MATRIX *view) {
    CameraView *cameraView = this->view;
    MATRIX inverse;
    VECTOR eye;
    VECTOR nearPoint;
    VECTOR farPoint;
    VECTOR *nearPtr;
    Plane *planes;
    s32 aspect;
    CameraView *cameraView2;
    s32 scale;

    copy32BytesFixedV0(&cameraView->view, view);
    aspect = cameraView->width * cameraView->aspectY / cameraView->aspectX;
    scale = (cameraView->height << 12) / aspect;
    ((u32 *)SCRATCH_VIEW_MATRIX)[0] = ONE;
    ((u32 *)SCRATCH_VIEW_MATRIX)[1] = 0;
    ((u32 *)SCRATCH_VIEW_MATRIX)[2] = (u16)scale;
    ((u32 *)SCRATCH_VIEW_MATRIX)[3] = 0;
    ((u32 *)SCRATCH_VIEW_MATRIX)[4] = ONE;
    ((u32 *)SCRATCH_VIEW_MATRIX)[5] = 0;
    ((u32 *)SCRATCH_VIEW_MATRIX)[6] = 0;
    ((u32 *)SCRATCH_VIEW_MATRIX)[7] = 0;
    matrixMul(SCRATCH_VIEW_MATRIX, SCRATCH_VIEW_MATRIX, view);
    matrixInvertRigid(&inverse, view);
    copy32BytesFixedV0SrcOut(&this->view->rotation, &inverse);
    nearPtr = &nearPoint;
    cameraView2 = this->view;
    cameraView2->rotation.t[0] = 0;
    cameraView2->rotation.t[1] = 0;
    cameraView2->rotation.t[2] = 0;
    nearPoint.vz = cameraView->near;
    nearPoint.vx = 0;
    nearPoint.vy = 0;
    farPoint.vz = cameraView->far;
    farPoint.vx = 0;
    farPoint.vy = 0;
    matrixTransformVec(&inverse, nearPtr, nearPtr);
    matrixTransformVec(&inverse, &farPoint, &farPoint);
    eye.vx = inverse.t[0];
    eye.vy = inverse.t[1];
    eye.vz = inverse.t[2];
    matrixRotateVecs(&inverse, (VECTOR *)this->view->planes, (VECTOR *)this->view->localPlanes, PLANE_COUNT);
    planes = this->view->planes;
    planeSetPoint(&planes[PLANE_LEFT], &eye);
    planeSetPoint(&planes[PLANE_RIGHT], &eye);
    planeSetPoint(&planes[PLANE_TOP], &eye);
    planeSetPoint(&planes[PLANE_BOTTOM], &eye);
    planeSetPoint(&planes[PLANE_NEAR], nearPtr);
    planeSetPoint(&planes[PLANE_FAR], &farPoint);
    lightsSetGteColors(this->lights);
}

/* Moves the plane to pass through point. */
void planeSetPoint(Plane *this, VECTOR *point) {
    this->distance = -(this->normal[0] * point->vx + this->normal[1] * point->vy +
                       this->normal[2] * point->vz);
}

/* Loads the model matrix m, combined with the view, into the GTE's rotation
 * and translation, and the camera's lights turned by m into its light
 * matrix. */
void setModelMatrixAndLights(MATRIX *m) {
    MATRIX local;

    setGteLightMatrix(SCRATCH_LIGHT_MATRIX, m);
    matrixMul(&local, SCRATCH_VIEW_MATRIX, m);
    gte_loadRotTrans(&local);
}

/* Loads the model matrix m, combined with the view, into the GTE's rotation
 * and translation. */
void setModelMatrix(MATRIX *m) {
    MATRIX local;

    matrixMul(&local, SCRATCH_VIEW_MATRIX, m);
    gte_loadRotTrans(&local);
}

/* Whether a sphere is at least partly inside the view frustum. */
s32 cameraIsSphereVisible(Camera *this, VECTOR *center, s32 radius) {
    Plane *planes = this->view->planes;

    if (!(planeIsSphereInside(&planes[PLANE_LEFT], center, radius) &&
          planeIsSphereInside(&planes[PLANE_RIGHT], center, radius) &&
          planeIsSphereInside(&planes[PLANE_TOP], center, radius) &&
          planeIsSphereInside(&planes[PLANE_BOTTOM], center, radius) &&
          planeIsSphereInside(&planes[PLANE_NEAR], center, radius) &&
          planeIsSphereInside(&planes[PLANE_FAR], center, radius))) {
        return 0;
    }
    return 1;
}

/* Whether a sphere is at least partly on the inner side of the plane. */
s32 planeIsSphereInside(Plane *this, VECTOR *center, s32 radius) {
    return planeGetDistance(this, center) > -radius;
}

/* How far point is from the plane, on its inner side. */
s32 planeGetDistance(Plane *this, VECTOR *point) {
    return (this->normal[0] * point->vx + this->normal[1] * point->vy +
            this->normal[2] * point->vz + this->distance) >> 12;
}

/* cameraClipLine's print of a pass's two outcodes */
const char D_80010594[16] = "%d:%04lx %04lx\n";

/* Clips the line from start to end to the sides of the view frustum. Returns
 * whether it is outside them. */
s32 cameraClipLine(Camera *this, SVECTOR *start, SVECTOR *end) {
    Plane *planes = this->view->planes;
    Outcodes *outcodes;
    s32 startCode;
    s32 endCode;
    s32 i;
    s32 j;

    for (i = 0, outcodes = CLIP_OUTCODES; i < SIDE_PLANE_COUNT; outcodes++, i++) {
        startCode = getFrustumOutcode(planes, start);
        endCode = getFrustumOutcode(planes, end);
        outcodes->start = startCode;
        outcodes->end = endCode;
        if ((startCode | endCode) == 0) {
            break;
        }
        if (startCode & endCode) {
            return 1;
        }
        if (startCode) {
            clipPointToFrustum(planes, start, end, startCode);
        }
        if (endCode) {
            clipPointToFrustum(planes, end, start, endCode);
        }
    }
    if (i > SIDE_PLANE_COUNT) {
        for (j = 0; j < i; j++) {
            printf(D_80010594, j, CLIP_OUTCODES[j].start, CLIP_OUTCODES[j].end);
        }
    }
    return 0;
}

/* The sides of the view frustum point is outside of, a bit for each. */
s32 getFrustumOutcode(Plane *planes, SVECTOR *point) {
    s32 outcode = 0;
    s32 bit = 1;
    Plane *plane = planes;
    s32 i;

    for (i = 0; i < SIDE_PLANE_COUNT; i++) {
        if (planeGetDistanceFixed(plane, point) < 0) {
            outcode |= bit;
        }
        plane++;
        bit *= 2;
    }
    return outcode;
}

/* Moves point toward other onto the first plane of outcode it is outside of. */
void clipPointToFrustum(Plane *planes, SVECTOR *point, SVECTOR *other, u32 outcode) {
    s32 distance;
    s32 span;

    while (!(outcode & 1)) {
        outcode >>= 1;
        planes++;
    }
    distance = planeGetDistanceFixed(planes, point) >> 12;
    span = (planeGetDistanceFixed(planes, other) >> 12) - distance;
    if (span != 0) {
        point->vx += (other->vx - point->vx) * -distance / span;
        point->vy += (other->vy - point->vy) * -distance / span;
        point->vz += (other->vz - point->vz) * -distance / span;
    }
}

/* How far point is from the plane, on its inner side, in 4.12 fixed point. */
s32 planeGetDistanceFixed(Plane *this, SVECTOR *point) {
    return this->normal[0] * point->vx + this->normal[1] * point->vy +
           this->normal[2] * point->vz + this->distance;
}

/* Clears the ordering table for a new frame. */
void cameraClearOt(Camera *this) {
    orderingTableClear(&this->ot);
    this->gsot.point = 0;
    this->gsot.offset = 0;
    this->gsot.org = (GsOT_TAG *)this->ot.slots;
    this->gsot.tag = (GsOT_TAG *)this->ot.slots;
}

/* Sets the size of the screen and the shape of its pixels, and the GTE's
 * screen offset to its center. Assigning height first keeps GCC's load of
 * aspectY from the stack after the load of this->view, as the game has it. */
void cameraSetScreen(Camera *this, s16 width, s16 height, s16 aspectX, s16 aspectY) {
    CameraView *view = this->view;

    view->height = height;
    view->width = width;
    view->aspectY = aspectY;
    view->aspectX = aspectX;
    gte_setOffsetX((view->width / 2) << 16);
    gte_setOffsetY((view->height / 2) << 16);
    cameraSetFov(this, view->fov);
}

/* Sets the field of view: the distance of the screen from the eye (half the
 * width over the tangent of half the angle), no nearer near plane than half of
 * it, and the frustum's planes relative to the eye. */
void cameraSetFov(Camera *this, s16 fov) {
    CameraView *view = this->view;
    s32 angle;
    s32 sin;
    s32 projection;
    s32 vertical;
    s32 cosX;
    s32 sinX;
    s32 cosY;
    s32 sinY;

    angle = fov;
    view->fov = angle;
    angle /= 2;
    sin = COS_SIN_TABLE[angle & 0xFFF].sin;
    projection = mul12(divide12(view->width / 2, sin), COS_SIN_TABLE[angle & 0xFFF].cos);
    view->projection = projection;
    gte_SetGeomScreen(projection);
    if (view->near < projection / 2) {
        view->near = projection / 2;
    }

    /* the left and the right side */
    cosX = COS_SIN_TABLE[angle & 0xFFF].cos;
    sinX = COS_SIN_TABLE[angle & 0xFFF].sin;
    view->localPlanes[PLANE_LEFT].normal[0] = cosX;
    view->localPlanes[PLANE_LEFT].normal[1] = 0;
    view->localPlanes[PLANE_LEFT].normal[2] = sinX;
    view->localPlanes[PLANE_LEFT].distance = 0;
    view->localPlanes[PLANE_RIGHT].normal[0] = -cosX;
    view->localPlanes[PLANE_RIGHT].normal[1] = 0;
    view->localPlanes[PLANE_RIGHT].normal[2] = sinX;
    view->localPlanes[PLANE_RIGHT].distance = 0;

    /* the top and the bottom, half the vertical field of view away */
    vertical = angle * view->aspectY / view->aspectX;
    cosY = COS_SIN_TABLE[vertical & 0xFFF].cos;
    sinY = COS_SIN_TABLE[vertical & 0xFFF].sin;
    view->localPlanes[PLANE_TOP].normal[0] = 0;
    view->localPlanes[PLANE_TOP].normal[1] = cosY;
    view->localPlanes[PLANE_TOP].normal[2] = sinY;
    view->localPlanes[PLANE_TOP].distance = 0;
    view->localPlanes[PLANE_BOTTOM].normal[0] = 0;
    view->localPlanes[PLANE_BOTTOM].normal[1] = -cosY;
    view->localPlanes[PLANE_BOTTOM].normal[2] = sinY;
    view->localPlanes[PLANE_BOTTOM].distance = 0;

    view->localPlanes[PLANE_NEAR].normal[0] = 0;
    view->localPlanes[PLANE_NEAR].normal[1] = 0;
    view->localPlanes[PLANE_NEAR].normal[2] = ONE;
    view->localPlanes[PLANE_NEAR].distance = 0;
    view->localPlanes[PLANE_FAR].normal[0] = 0;
    view->localPlanes[PLANE_FAR].normal[1] = 0;
    view->localPlanes[PLANE_FAR].normal[2] = -ONE;
    view->localPlanes[PLANE_FAR].distance = 0;
}

/* Sets the near plane, no nearer than half the distance of the screen. */
void cameraSetNear(Camera *this, s32 near) {
    CameraView *view = this->view;
    s32 nearest = view->projection / 2;

    if (near < nearest) {
        near = nearest;
    }
    view->near = near;
}

/* Sets the far plane. */
void cameraSetFar(Camera *this, s32 far) {
    this->view->far = far;
}

/* The distance of the screen from the eye. */
s16 cameraGetProjection(Camera *this) {
    return this->view->projection;
}

/* The field of view. */
s16 cameraGetFov(Camera *this) {
    return this->view->fov;
}

/* Gives camera the lights until this is destroyed. */
LightsOverride *lightsOverrideInit(LightsOverride *this, Camera *camera, Lights *lights) {
    this->camera = camera;
    this->saved = camera->lights;
    camera->lights = lights;
    cameraApplyLights(camera);
    return this;
}

/* Gives the camera its lights back. */
void lightsOverrideDestroy(LightsOverride *this, s32 flags) {
    this->camera->lights = this->saved;
    cameraApplyLights(this->camera);
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}
