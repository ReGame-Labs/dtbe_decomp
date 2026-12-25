/* The collision shapes the fight tests against each other: spheres (a position, a radius and an owner) and
 * their overlap test; then the terrain probe, which finds where a segment crosses the collision lines of the
 * stage (COLLISION_LINKS), and the line helpers. */

#include "common.h"
#include "battle/game_classes.h"
#include "engine/gfx/camera.h"
#include "engine/gfx/prim/build_line_f3.h"
#include "engine/gfx/prim_buffer.h"
#include "engine/math/divide.h"
#include "engine/math/matrix.h"
#include "engine/math/sin_cos.h"
#include "engine/system/memory.h"

s32 isInTerrainLineSpanXY(TerrainLine *line, s32 x, s32 y);

/* Constructs a sphere of owner at position with radius: CollisionShape_init's fields, inlined, with unk10 = 0,
 * then its own virtual table (as CollisionSphere_initDisabled).
 * The match depends on the virtual table stored after the base fields (vtable first gives other registers to
 * the flags), and on reading the three words of position before storing any, as vecCopy does. */
CollisionSphere *CollisionSphere_init(CollisionSphere *this, Vec3 *position, s32 radius, void *owner) {
    s32 x;
    s32 y;
    s32 z;

    this->link.next = &this->link;
    this->link.prev = &this->link;
    this->owner = owner;
    this->unk10 = 0;
    this->entity = NULL;
    this->hitDamage = 0;
    this->hitKind = 0;
    this->hitKnockback.vx = 0;
    this->hitKnockback.vy = 0;
    this->hitKnockback.vz = 0;
    this->hitKnockbackPad = 0;
    this->flags.bits.disabled = 0;
    this->flags.bits.touched = 0;
    this->vtable = COLLISION_SPHERE_VTABLE;
    x = position->vx;
    y = position->vy;
    z = position->vz;
    this->radius = radius;
    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
    return this;
}

/* Whether the two spheres overlap: their centres are nearer than the sum of their radii (never when other's
 * unk10 is set). */
s32 CollisionSphere_overlaps(CollisionSphere *this, CollisionSphere *other) {
    VECTOR delta;
    s32 x;
    s32 y;
    s32 z;

    if (other->unk10 != 0) {
        return 0;
    }
    /* The match depends on x, y and z each set twice (read, then subtract): set-once locals let sched1 sink
     * every load to its subtraction. */
    x = this->position.vx;
    y = this->position.vy;
    z = this->position.vz;
    x -= other->position.vx;
    y -= other->position.vy;
    z -= other->position.vz;
    delta.vx = x;
    delta.vy = y;
    delta.vz = z;
    return vecGetLength(&delta) < this->radius + other->radius;
}

/* the points CollisionSphere_draw outlines a sphere through: the unit circle (1.0 = 0x1000) every 45 degrees from
 * the top, back to it; the pool its local copy is initialized from */
const SVECTOR COLLISION_SPHERE_OUTLINE[9] = {
    { 0, 0x1000, 0, 0x1000 },
    { 0xB50, 0xB50, 0, 0x1000 },
    { 0x1000, 0, 0, 0x1000 },
    { 0xB50, -0xB50, 0, 0x1000 },
    { 0, -0x1000, 0, 0x1000 },
    { -0xB50, -0xB50, 0, 0x1000 },
    { -0x1000, 0, 0, 0x1000 },
    { -0xB50, 0xB50, 0, 0x1000 },
    { 0, 0x1000, 0, 0x1000 },
};

/* the outline's storage: word-aligned, so the copy is the game's block move */
typedef union {
    /* 0x00 */ SVECTOR points[9];
    /* 0x00 */ u32 words[18];
} SphereOutline;

/* Copies v into a matrix's translation, the three words read before any is stored. */
static inline void setTranslation(long *t, Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    t[0] = x;
    t[1] = y;
    t[2] = z;
}

/* Draws the sphere's outline (slot 0x18, shapeListDraw): the collision points of COLLISION_SPHERE_OUTLINE,
 * turned by the camera and scaled to the sphere's radius at its position; four LINE_F3 through them. The match
 * depends on the radius taken as a local before matrixScale. */
void CollisionSphere_draw(CollisionSphere *this, Camera *camera) {
    SphereOutline outline;
    union {
        MATRIX matrix;
        PolyG3Shape shape;
    } u;
    u8 *packet;
    u_long *ot;
    s32 radius;
    s32 i;

    outline = *(const SphereOutline *)COLLISION_SPHERE_OUTLINE;
    u.matrix = camera->view->rotation;
    setTranslation(u.matrix.t, &this->position);
    radius = this->radius;
    matrixScale(&u.matrix, radius, radius, radius);
    setModelMatrix(&u.matrix);
    u.shape.flags = 0;
    u.shape.colors[0] = this->flags.bits.disabled ? 0xFFFF80 : 0xFFFFFF;
    u.shape.corners[0] = &outline.points[0];
    u.shape.corners[1] = &outline.points[1];
    u.shape.corners[2] = &outline.points[2];
    packet = PRIM_BUFFER_FREE;
    ot = camera->ot.slots;
    i = 4;
    do {
        packet = buildLineF3(&u.shape, packet, ot, 0x10);
        PRIM_BUFFER_FREE = packet;
        u.shape.corners[0] += 2;
        u.shape.corners[1] += 2;
        u.shape.corners[2] += 2;
    } while (--i != 0);
}

/* Constructs a CollisionShape at this: unlinked, with owner and unk10, no entity, no hits added, neither
 * disabled nor touched. Written on CollisionSphere, which spells out the hit fields CollisionShape leaves as a
 * gap. */
CollisionSphere *CollisionShape_init(CollisionSphere *this, s32 unk10, void *owner) {
    this->vtable = COLLISION_SHAPE_VTABLE;
    this->link.next = &this->link;
    this->link.prev = &this->link;
    this->owner = owner;
    this->unk10 = unk10;
    this->entity = NULL;
    this->hitDamage = 0;
    this->hitKind = 0;
    this->hitKnockback.vx = 0;
    this->hitKnockback.vy = 0;
    this->hitKnockback.vz = 0;
    this->hitKnockbackPad = 0;
    this->flags.bits.disabled = 0;
    this->flags.bits.touched = 0;
    return this;
}

/* Returns unk10 (the overlap test needs the other's to be 0). */
s32 func_80076204(CollisionShape *this) {
    return this->unk10;
}

/* The entity the shape belongs to. */
void *CollisionShape_getEntity(CollisionShape *this) {
    return this->entity;
}

/* CollisionShape's destructor: takes it out of its list. */
void CollisionShape_destroy(CollisionShape *this, s32 flags) {
    this->vtable = COLLISION_SHAPE_VTABLE;
    listRemove(&this->link);
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Sets the shape's owner (the CollisionOwner told of each touch). */
void CollisionShape_setOwner(CollisionShape *this, void *owner) {
    this->owner = owner;
}

/* Sets the entity the shape belongs to. */
void CollisionShape_setEntity(CollisionShape *this, void *entity) {
    this->entity = entity;
}

/* Disables the shape (collideShapes skips it) or enables it again; no caller found. */
void CollisionShape_setDisabled(CollisionShape *this, s32 disabled) {
    this->flags.bits.disabled = disabled;
}

/* Whether the shape is disabled. */
s32 CollisionShape_isDisabled(CollisionShape *this) {
    return this->flags.bits.disabled;
}

/* Whether the shape touched another; no caller found. */
s32 CollisionShape_isTouched(CollisionShape *this) {
    return this->flags.bits.touched;
}

/* Forgets that the shape touched another. */
void CollisionShape_clearTouched(CollisionShape *this) {
    this->flags.bits.touched = 0;
}

/* Adds node at the end of the list head (listAppend); no caller found. */
void func_800762D4(ListNode *head, ListNode *node) {
    listAppend(head, node);
}

/* Constructs a CollisionOwner: only its virtual table, whose slot 0x08 is told of each touch. */
CollisionOwner *CollisionOwner_init(CollisionOwner *this) {
    this->vtable = COLLISION_OWNER_VTABLE;
    return this;
}

/* CollisionOwner's destructor. */
void CollisionOwner_destroy(CollisionOwner *this, s32 flags) {
    this->vtable = COLLISION_OWNER_VTABLE;
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* CollisionSphere's destructor: CollisionShape's, inlined. */
void CollisionSphere_destroy(CollisionShape *this, s32 flags) {
    this->vtable = COLLISION_SHAPE_VTABLE;
    listRemove(&this->link);
    if (flags & DESTROY_FREE) {
        operatorDelete(this);
    }
}

/* Constructs a disabled sphere of owner: CollisionShape_init's fields, inlined, with unk10 = 0, then
 * flags.bits.disabled set. */
CollisionSphere *CollisionSphere_initDisabled(CollisionSphere *this, void *owner) {
    this->link.next = &this->link;
    this->link.prev = &this->link;
    this->owner = owner;
    this->unk10 = 0;
    this->entity = NULL;
    this->hitDamage = 0;
    this->hitKind = 0;
    this->hitKnockback.vx = 0;
    this->hitKnockback.vy = 0;
    this->hitKnockback.vz = 0;
    this->hitKnockbackPad = 0;
    this->flags.bits.disabled = 0;
    this->flags.bits.touched = 0;
    this->vtable = COLLISION_SPHERE_VTABLE;
    this->flags.bits.disabled = 0;
    this->flags.bits.disabled = 1;
    return this;
}

/* Copies the sphere's centre to out and returns out; nothing calls it.
 * The match depends on reading the three words before storing any, as vecCopy does. */
Vec3 *CollisionSphere_getPosition(CollisionSphere *this, Vec3 *out) {
    s32 x = this->position.vx;
    s32 y = this->position.vy;
    s32 z = this->position.vz;

    out->vx = x;
    out->vy = y;
    out->vz = z;
    return out;
}

/* Moves the sphere's centre to in.
 * The match depends on reading the three words before storing any, as vecCopy does. */
void CollisionSphere_setPosition(CollisionSphere *this, Vec3 *in) {
    s32 x = in->vx;
    s32 y = in->vy;
    s32 z = in->vz;

    this->position.vx = x;
    this->position.vy = y;
    this->position.vz = z;
}

/* Sets the sphere's radius. */
void CollisionSphere_setRadius(CollisionSphere *this, s32 radius) {
    this->radius = radius;
}

/* The sphere's radius. */
s32 CollisionSphere_getRadius(CollisionSphere *this) {
    return this->radius;
}

/* Constructs a terrain probe, starting at the first link of COLLISION_LINKS. */
TerrainProbe *TerrainProbe_init(TerrainProbe *this) {
    this->link = (MeshSceneLink *)getCollisionLinks()->next;
    return this;
}

s32 castTerrainLink(MeshSceneLink *link, TerrainProbe *probe, Vec3 *start, Vec3 *end);
void moveCollisionLinkToFront(MeshSceneLink *link);

/* Whether the node of the link is hidden: mesh_scene.h's C++ inline meshSceneLinkIsHidden, for this C file. */
static inline s32 linkIsHidden(MeshSceneLink *link) {
    return link->shown ^ 1;
}

/* Sets the probe's normal to its line's, rotated by world. */
static inline void setWorldNormal(TerrainProbe *probe, MATRIX *world) {
    probe->normal.vx = probe->line.normalX;
    probe->normal.vy = probe->line.normalY;
    probe->normal.vz = 0;
    matrixRotateVec(world, &probe->normal, &probe->normal);
}

/* Casts the segment from start to end at the collision lines of the shown links of COLLISION_LINKS, in order: at
 * the first link hit (castTerrainLink), moves it to the front of the list, keeps it, rotates the hit line's normal
 * by its matrix and returns 1; returns 0 when none is hit. The match depends on each end copied in its own block
 * (its own registers), reading the three words before storing any as vecCopy does, and on the normal set in
 * setWorldNormal (the link's matrix is read before the stores). */
s32 TerrainProbe_cast(TerrainProbe *this, Vec3 *start, Vec3 *end) {
    ListNode *links;
    MeshSceneLink *link;

    {
        s32 x = start->vx;
        s32 y = start->vy;
        s32 z = start->vz;

        this->start.vx = x;
        this->start.vy = y;
        this->start.vz = z;
    }
    {
        s32 x = end->vx;
        s32 y = end->vy;
        s32 z = end->vz;

        this->end.vx = x;
        this->end.vy = y;
        this->end.vz = z;
    }
    links = getCollisionLinks();
    for (link = (MeshSceneLink *)links->next; &link->link != links; link = (MeshSceneLink *)link->link.next) {
        if (!linkIsHidden(link) && castTerrainLink(link, this, start, end)) {
            moveCollisionLinkToFront(link);
            this->link = link;
            setWorldNormal(this, link->world);
            return 1;
        }
    }
    return 0;
}

/* The link of COLLISION_LINKS hit last. */
MeshSceneLink *TerrainProbe_getLink(TerrainProbe *this) {
    return this->link;
}

/* Returns this; nothing calls it. */
TerrainProbe *func_80076590(TerrainProbe *this) {
    return this;
}

/* The world matrix of the link hit last: the stage part the segment crossed. */
MATRIX *TerrainProbe_getMatrix(TerrainProbe *this) {
    return this->link->world;
}

/* The normal of the line hit, in world space. */
VECTOR *TerrainProbe_getNormal(TerrainProbe *this) {
    return &this->normal;
}

Vec3 *getCrossingPoint(Vec3 *out, VECTOR *ends, s32 startDistance, s32 endDistance);

/* Where the segment crossed the line hit (getCrossingPoint of its ends and their distances); returns out. */
Vec3 *TerrainProbe_getHitPoint(TerrainProbe *this, Vec3 *out) {
    getCrossingPoint(out, &this->start, this->startDistance, this->endDistance);
    return out;
}

/* Sets out to the point where a segment crosses a line, from its two ends and their signed distances to the line:
 * end + (start - end) * -endDistance / (startDistance - endDistance), in 4.12 fixed point; returns out. The match
 * depends on the second end taken through a pointer of its own and on one local d holding the difference, the
 * quotient and the sum in turn (a single expression gives the difference another register). */
Vec3 *getCrossingPoint(Vec3 *out, VECTOR *ends, s32 startDistance, s32 endDistance) {
    VECTOR *end = &ends[1];
    s32 *o, *a, *b;
    s32 i;

    startDistance -= endDistance;
    endDistance = -endDistance;
    o = &out->vx;
    a = (s32 *)&ends->vx;
    b = (s32 *)&end->vx;
    for (i = 2; i >= 0; i--) {
        s32 d = *a++ - *b;

        d = divide12(((s64)d * endDistance) >> 12, startDistance);
        d += *b++;
        *o++ = d;
    }
    return out;
}

s32 getTerrainLineDot(TerrainLine *this, VECTOR *point);
s32 getTerrainLineDistance(TerrainLine *this, VECTOR *point);
s32 isInTerrainLineSpan(TerrainLine *this, VECTOR *point);
u32 *swapTerrainLines(u32 *a, u32 *b);
VECTOR TERRAIN_UP; /* a Vec3 (setTerrainUp), read as a VECTOR */

/* Casts the segment from start to end at the link's collision lines: both ends must lie near the link's plane
 * (|vz| < 8 in world space). Takes the ends into the link's space (flattened onto it) and returns 1 at the first
 * line facing TERRAIN_UP that the segment crosses from its front to its back within its span, after moving that
 * line to the front of the link's lines and copying it with the two distances into the probe; returns 0 when
 * none is crossed. */
s32 castTerrainLink(MeshSceneLink *link, TerrainProbe *probe, Vec3 *start, Vec3 *end) {
    MATRIX toLocal;
    VECTOR up;
    TerrainLine *line;
    s32 i;
    s32 startDistance;
    s32 endDistance;

    if (abs(start->vz) >= 8 || abs(end->vz) >= 8) {
        return 0;
    }
    matrixInvertRigid(&toLocal, link->world);
    matrixTransformVec(&toLocal, &probe->localStart, (VECTOR *)start);
    matrixTransformVec(&toLocal, &probe->localEnd, (VECTOR *)end);
    probe->localStart.vz = 0;
    probe->localEnd.vz = 0;
    matrixRotateVec(&toLocal, &up, &TERRAIN_UP);
    line = (TerrainLine *)link->lines;
    for (i = link->lineCount; i != 0; i--, line++) {
        if (getTerrainLineDot(line, &up) >= 0) {
            startDistance = getTerrainLineDistance(line, &probe->localStart);
            endDistance = getTerrainLineDistance(line, &probe->localEnd);
            if (startDistance >= 0 && endDistance < 0) {
                getCrossingPoint((Vec3 *)&probe->localHit, &probe->localStart, startDistance, endDistance);
                if (isInTerrainLineSpan(line, &probe->localHit)) {
                    probe->line = *(TerrainLine *)swapTerrainLines((u32 *)line, (u32 *)link->lines);
                    probe->startDistance = startDistance;
                    probe->endDistance = endDistance;
                    return 1;
                }
            }
        }
    }
    return 0;
}

/* The dot product of the line's normal with point (x, y). */
s32 getTerrainLineDot(TerrainLine *this, VECTOR *point) {
    return this->normalX * point->vx + this->normalY * point->vy;
}

/* The line equation at point (x, y): its signed distance from the line, scaled by the normal. */
s32 getTerrainLineDistance(TerrainLine *this, VECTOR *point) {
    return this->normalX * point->vx + this->normalY * point->vy + this->offset;
}

/* Whether point (x, y) lies between the line's endpoints (isInTerrainLineSpanXY). */
s32 isInTerrainLineSpan(TerrainLine *this, VECTOR *point) {
    return isInTerrainLineSpanXY(this, point->vx, point->vy);
}

/* Whether (x, y) lies between the line's endpoints: inside the circle whose diameter joins them,
 * (x - x0)(x - x1) + (y - y0)(y - y1) < 1. */
s32 isInTerrainLineSpanXY(TerrainLine *line, s32 x, s32 y) {
    return (x - line->x0) * (x - line->x1) + (y - line->y0) * (y - line->y1) < 1;
}

/* Swaps two lines (four words each) by xor (swapFourWords' body, a == b left alone) and returns b: its one
 * caller moves the line hit to the front of the link's lines. */
u32 *swapTerrainLines(u32 *a, u32 *b) {
    u32 a0, b0, a1, b1;

    /* The match depends on b == a (the game compares b first). */
    if (b == a) {
        return b;
    }
    a0 = a[0];
    b0 = b[0];
    a1 = a[1];
    b1 = b[1];
    b0 ^= a0;
    b1 ^= a1;
    a0 ^= b0;
    a1 ^= b1;
    b0 ^= a0;
    b1 ^= a1;
    a[0] = a0;
    b[0] = b0;
    a[1] = a1;
    b[1] = b1;

    a0 = a[2];
    b0 = b[2];
    a1 = a[3];
    b1 = b[3];
    b0 ^= a0;
    b1 ^= a1;
    a0 ^= b0;
    a1 ^= b1;
    b0 ^= a0;
    b1 ^= a1;
    a[2] = a0;
    b[2] = b0;
    a[3] = a1;
    b[3] = b1;
    return b;
}

/* Sets the up vector of the terrain (the fight passes (0, -0x1000, 0)) and returns it.
 * The match depends on reading the three words before storing any, as vecCopy does. */
Vec3 *setTerrainUp(Vec3 *v) {
    s32 x = v->vx;
    s32 y = v->vy;
    s32 z = v->vz;

    TERRAIN_UP.vx = x;
    TERRAIN_UP.vy = y;
    TERRAIN_UP.vz = z;
    return (Vec3 *)&TERRAIN_UP;
}

/* Returns the list of the mesh scene links that have collision lines (mesh_scene.h). */
ListNode *getCollisionLinks(void) {
    return &COLLISION_LINKS;
}

/* Moves a link to the front of COLLISION_LINKS: TerrainProbe_cast does it with the link it hit. */
void moveCollisionLinkToFront(MeshSceneLink *link) {
    listRemove(&link->link);
    listInsertAfter(&COLLISION_LINKS, &link->link);
}

/* Moves a link to the back of COLLISION_LINKS, where meshSceneHideNode puts the hidden ones. */
void moveCollisionLinkToBack(MeshSceneLink *link) {
    listRemove(&link->link);
    link->link.next = &COLLISION_LINKS;
    link->link.prev = COLLISION_LINKS.prev;
    COLLISION_LINKS.prev->next = &link->link;
    COLLISION_LINKS.prev = &link->link;
}

extern MATRIX D_800108B4;

/* Adds a shown link at the front of COLLISION_LINKS, with the matrix D_800108B4 and the collision lines given
 * (the stages build them with initTerrainLine). */
void addCollisionLink(MeshSceneLink *link, s32 *lines, s32 lineCount) {
    listInsertAfter(&COLLISION_LINKS, &link->link);
    link->world = &D_800108B4;
    link->lines = lines;
    link->lineCount = lineCount;
    link->shown = 1;
}

/* Builds the line from `from` to `to`: its endpoints, then its normal (the cosine and sine of the angle of
 * ratan2(x0 - x1, y1 - y0)) and the offset that puts both endpoints at distance 0. The match depends on the
 * normal read into locals (the stored fields reload as lhu) and on the angle masked in the index (masked into
 * the local, the table's address loads after the mask). */
void initTerrainLine(TerrainLine *this, const DVECTOR *from, const DVECTOR *to) {
    s32 angle;
    s32 normalX;
    s32 normalY;

    this->x0 = from->vx;
    this->y0 = from->vy;
    this->x1 = to->vx;
    this->y1 = to->vy;
    angle = ratan2(this->x0 - this->x1, this->y1 - this->y0);
    normalX = COS_SIN_TABLE[angle & 0xFFF].cos;
    this->normalX = normalX;
    normalY = COS_SIN_TABLE[angle & 0xFFF].sin;
    this->normalY = normalY;
    this->offset = -(normalX * this->x0 + normalY * this->y0);
}

/* Fills out with the hit line's normal scaled by run * endDistance / ((endDistance - startDistance) / 2), run
 * being the x extent of the segment in the link's space (no caller in the game). The match depends on x and y
 * each computed in place, product, quotient, then scaled: written as one expression per component, cse shares
 * the product and the quotient between them. */
void func_80076BB4(TerrainProbe *this, VECTOR *out) {
    s32 run = this->localEnd.vx - this->localStart.vx;
    s32 half = (this->endDistance - this->startDistance) / 2;
    s32 x;
    s32 y;

    x = run * this->endDistance;
    x /= half;
    y = run * this->endDistance;
    y /= half;
    x = mul12(x, this->line.normalX);
    y = mul12(y, this->line.normalY);
    out->vx = x;
    out->vy = y;
    out->vz = 0;
}

/* Turns the angle from toward target by at most step (12-bit angles, the short way round). */
s32 turnAngleToward(s32 target, s32 from, s32 step) {
    s16 delta = ((target - from - 0x800) & 0xFFF) - 0x800;

    if (delta < -step) {
        delta = -step;
    } else if (step < delta) {
        delta = step;
    }
    return from + delta;
}

const VtableEntry COLLISION_SPHERE_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, CollisionSphere_overlaps),
    VTABLE_ENTRY(0, CollisionSphere_destroy),
    VTABLE_ENTRY(0, CollisionSphere_draw),
    VTABLE_END,
};
const VtableEntry COLLISION_OWNER_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, func_8003DF08),
    VTABLE_ENTRY(0, CollisionOwner_destroy),
    VTABLE_END,
};
const VtableEntry COLLISION_SHAPE_VTABLE[] VTABLE_ALIGN = {
    VTABLE_START(0),
    VTABLE_ENTRY(0, func_8003DF08),
    VTABLE_ENTRY(0, CollisionShape_destroy),
    VTABLE_ENTRY(0, func_8003DF08),
    VTABLE_END,
};
