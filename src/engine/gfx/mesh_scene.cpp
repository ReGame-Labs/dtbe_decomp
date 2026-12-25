/* writes out the inline functions of its header */
#pragma implementation
#include "common.h"
#include "engine/gfx/mesh_scene.h"
#include "engine/gfx/scene_graph.h"
#include "engine/math/block_copy.h"
#include "engine/gfx/tmd.h"
#include "engine/cd/file_load.h"
#include "engine/lib/list.h"
#include "engine/system/memory.h"
#include "vtable.h"
#include "overlay.h"

/* From battle/game_classes.h; the overlay that has it supplies it. */
EXTERN_C_BEGIN
ListNode *getCollisionLinks(void);
EXTERN_C_END

/* transformGetWorld inlined, as meshSceneGetWorldMatrix and meshSceneLoad use
 * it: the matrix copy is copyMatrix (see engine/math/block_copy.h). */
static inline MATRIX *sceneObjectGetWorld(SceneObject *object) {
    Transform *parent;
    Transform *transform;

    transform = &object->transform;
    if (object->transform.valid) {
        return &object->transform.world;
    }
    parent = object->transform.parent;
    if (parent == NULL || parent == transform) {
        return copyMatrix(&object->transform.world, &object->transform.local.m);
    }
    object->transform.valid = 1;
    return matrixMul(&object->transform.world, transformGetWorld(parent), &object->transform.local.m);
}

/* Builds an empty scene: no file and no meshes. */
MeshScene *meshSceneInit(MeshScene *meshScene) {
    s32 i;

    groupInit(&meshScene->group);
    meshScene->file = NULL;
    for (i = MESH_SCENE_MESHES - 1; i >= 0; i--) {
        meshScene->meshes[i] = NULL;
    }
    return meshScene;
}

/* Deletes the meshes and the links, unlinking each from its list, frees the
 * file, then destroys the group. */
void meshSceneDestroy(MeshScene *meshScene, s32 flags) {
    Mesh **meshes = meshScene->meshes;
    MeshSceneLink *link;
    s32 i;

    for (i = MESH_SCENE_MESHES - 1; i >= 0; i--) {
        if (*meshes != NULL) {
            SceneObject *object = &(*meshes)->object;
            object->vtable->destroy.func((u8 *)object + object->vtable->destroy.delta, DESTROY_DELETE);
        }
        meshes++;
    }
    if (meshScene->links != NULL) {
        /* new[] keeps the element count two words before the array */
        link = meshScene->links + ((s32 *)meshScene->links)[-2];
        while (meshScene->links != link) {
            link--;
            link->link.next->prev = link->link.prev;
            link->link.prev->next = link->link.next;
            link->link.next = &link->link;
            link->link.prev = &link->link;
        }
        operatorVecDelete((s32 *)meshScene->links - 2);
    }
    mainHeapFree(meshScene->file);
    groupDestroy(&meshScene->group, DESTROY_BASES);
    if (flags & DESTROY_FREE) {
        operatorDelete(meshScene);
    }
}

/* Loads the scene file at path: uploads its TIMs, relocates its TMD, builds
 * a Mesh per object in the scene's group and a link per node (appended to
 * COLLISION_LINKS, which it gets from getCollisionLinks, in an overlay, when the node
 * has collision lines), then sets up the nodes (meshSceneInitNodes). */
void meshSceneLoad(MeshScene *meshScene, char *path) {
    MeshSceneFile *file;
    s32 *raw;
    MeshSceneLink *links;
    s16 *nodes;
    s32 count;
    s32 i;

    file = (MeshSceneFile *)loadFile(path);
    meshScene->file = file;
    {
        s32 j;
        for (j = 0; j < MESH_SCENE_FILE_SLOTS; j++) {
            if (file->tmds[j] != NULL) {
                file->tmds[j] = (TmdHeader *)((u32)file->tmds[j] + (u32)file);
            }
        }
    }
    {
        s32 j;
        for (j = 0; j < MESH_SCENE_FILE_SLOTS; j++) {
            if (file->collisions[j] != NULL) {
                file->collisions[j] = (MeshSceneCollision *)((u32)file->collisions[j] + (u32)file);
            }
        }
    }
    {
        u32 *tims = (u32 *)((u32)file->tims + (u32)file);
        file->nodes = (s16 *)((u32)file->nodes + (u32)file);
        file->tims = tims;
        uploadTims(tims);
        mainHeapShrink(file, (u8 *)tims - (u8 *)file);
    }
    count = *file->nodes;
    nodes = file->nodes + 1;
    meshScene->nodeCount = count;
    raw = (s32 *)operatorVecNew(count * sizeof(MeshSceneLink) + 8);
    raw[0] = count;
    links = (MeshSceneLink *)(raw + 2);
    {
        s32 j;
        MeshSceneLink *link = links;
        for (j = count - 1; j != -1; j--) {
            link->link.next = &link->link;
            link->link.prev = &link->link;
            link++;
        }
    }
    MeshSceneLink *link = links;
    meshScene->links = link;
    for (i = 0; i < count; i++, link++) {
        TmdHeader *tmd = file->tmds[nodes[i]];
        Mesh **meshSlot;

        tmdHeaderRelocate(tmd);
        /* The two zero terms keep the slot address from being strength-reduced
         * and fix its expansion order; the match depends on this form. */
        s32 offset = (i ^ (i & ~i)) * 4;
        Mesh **meshBase = (Mesh **)((u8 *)meshScene + 8 + (offset & ~offset));
        meshSlot = (Mesh **)((u8 *)meshBase + offset);
        *meshSlot = meshInit((Mesh *)operatorNew(sizeof(Mesh)),
                             tmdHeaderGetObject(tmd, 0), 0);
        groupAddChild(&meshScene->group, &(*meshSlot)->object);
        s32 *lines = meshSceneGetCollisionLines(meshScene, i);
        Mesh *mesh = *meshSlot;
        link->lines = lines;
        link->world = sceneObjectGetWorld(&mesh->object);
        link->lineCount = meshSceneGetCollisionCount(meshScene, i);
        link->shown = 1;
        if (link->lines != NULL && link->lineCount != 0) {
            ListNode *head = getCollisionLinks();
            link->link.next = head;
            link->link.prev = head->prev;
            head->prev->next = &link->link;
            head->prev = &link->link;
        }
    }
    meshSceneInitNodes(meshScene);
}

/* Sets each node's local matrix from its MeshScenePose (the rotation, then
 * the translation). It copies a MATRIX as a block move (see
 * engine/math/block_copy.h). */
void meshSceneInitNodes(MeshScene *meshScene) {
    s16 *nodes = meshScene->file->nodes;
    s32 count = *nodes++;
    MeshScenePose *poses = (MeshScenePose *)(nodes + count * MESH_SCENE_NODE_ARRAYS);
    s16 *parents = nodes + count * MESH_SCENE_NODE_PARENT;
    Mesh **mesh;
    MATRIX local;
    s32 i;
    s32 j;
    s32 vx;
    s32 vy;
    s32 vz;

    for (i = 0; i < count; i++, poses++) {
        Mesh *mesh0;
        Transform *transform;

        matrixInitFromQuaternion(&local, &poses->rotation);
        vx = poses->translation.vx;
        vy = poses->translation.vy;
        vz = poses->translation.vz;
        mesh0 = meshScene->meshes[i];
        local.t[0] = vx;
        local.t[1] = vy;
        local.t[2] = vz;
        transform = NULL;
        if (mesh0 != NULL) {
            transform = &mesh0->object.transform;
        }
        transform->valid = 0;
        /* count & ~count is zero; the match depends on keeping the matrix
         * address a non-constant loop invariant (see meshSceneLoad). */
        copyMatrix(&transform->local.m, (MATRIX *)((u8 *)&local + (count & ~count)));
    }
    j = 0;
    if (count > 0) {
        mesh = meshScene->meshes;
        do {
            s32 parent = parents[j];
            if (parent >= 0) {
                Mesh *parentMesh = meshScene->meshes[parent];
                Transform *parentTransform = NULL;
                if (parentMesh != NULL) {
                    parentTransform = &parentMesh->object.transform;
                }
                transformSetParentKeepLocalInline(&(*mesh)->object.transform, parentTransform);
            }
            mesh++;
            j++;
        } while (j < count);
    }
}

/* Makes `parent` the parent transform of the nodes that have none. */
void meshSceneSetParent(MeshScene *meshScene, Transform *parent) {
    s16 *nodes = meshScene->file->nodes;
    s32 count = *nodes++;
    s16 *parents = nodes + count * MESH_SCENE_NODE_PARENT;
    s32 i;

    for (i = 0; i < count; i++) {
        if (parents[i] < 0) {
            transformSetParentKeepLocalInline(&meshScene->meshes[i]->object.transform, parent);
        }
    }
}

/* Sets the local matrix of a node's mesh, if it has one: its world matrix
 * goes out of date. It copies the MATRIX as a block move, as
 * meshSceneInitNodes does. */
void meshSceneSetLocalMatrix(MeshScene *meshScene, MATRIX *local, s32 node) {
    Mesh *mesh = meshScene->meshes[node];
    Transform *transform = NULL;

    if (mesh != NULL) {
        transform = &mesh->object.transform;
    }
    transform->valid = 0;
    copy32BytesFixedLow(&transform->local, local);
}

/* Prepares the TMD of a node again (tmdHeaderRelocate) and returns its first
 * object. */
TmdObject *meshSceneRelocateNodeTmd(MeshScene *meshScene, s32 node) {
    MeshSceneFile *file = meshScene->file;
    s16 *tmdIndex = file->nodes + 1;
    TmdHeader *tmd = file->tmds[tmdIndex[node]];

    tmdHeaderRelocate(tmd);
    return tmdHeaderGetObject(tmd, 0);
}

/* The number of nodes. */
s32 meshSceneGetNodeCount(MeshScene *meshScene) {
    return meshScene->nodeCount;
}

/* The number of collision lines of a node, or 0 if it has none or is hidden. */
s32 meshSceneGetCollisionCount(MeshScene *meshScene, s32 node) {
    MeshSceneFile *file = meshScene->file;
    s16 *nodes = file->nodes;
    s32 count = *nodes++;
    s16 *hidden = nodes + count * MESH_SCENE_NODE_HIDDEN;
    MeshSceneCollision *collision = file->collisions[nodes[node]];

    if (collision == NULL || hidden[node] != 0) {
        return 0;
    }
    return collision->lineCount;
}

/* The collision lines of a node, or NULL if it has none or is hidden. */
s32 *meshSceneGetCollisionLines(MeshScene *meshScene, s32 node) {
    MeshSceneFile *file = meshScene->file;
    s16 *nodes = file->nodes;
    s32 count = *nodes++;
    s16 *hidden = nodes + count * MESH_SCENE_NODE_HIDDEN;
    MeshSceneCollision *collision = file->collisions[nodes[node]];

    if (collision == NULL || hidden[node] != 0) {
        return NULL;
    }
    return &collision->lines;
}

/* The mesh of a node. */
Mesh *meshSceneGetMesh(MeshScene *meshScene, s32 node) {
    return meshScene->meshes[node];
}

/* The matrix of a node relative to its parent. */
MATRIX *meshSceneGetLocalMatrix(MeshScene *meshScene, s32 node) {
    return &meshScene->meshes[node]->object.transform.local.m;
}

/* The world matrix of a node's mesh, worked out again if it is out of date:
 * transformGetWorld inlined (sceneObjectGetWorld). */
MATRIX *meshSceneGetWorldMatrix(MeshScene *meshScene, s32 node) {
    return sceneObjectGetWorld(&meshScene->meshes[node]->object);
}

/* Hides a node, moving its link, if it is in COLLISION_LINKS, to the back. */
void meshSceneHideNode(MeshScene *meshScene, s32 node) {
    s16 *nodes;
    s32 count;

    meshScene->links[node].shown = 0;
    if (!listIsAlone(&meshScene->links[node].link)) {
        moveCollisionLinkToBack(&meshScene->links[node].link);
    }
    nodes = meshScene->file->nodes;
    count = *nodes++;
    nodes += count * MESH_SCENE_NODE_HIDDEN;
    nodes[node] = 1;
}

/* Shows a node that meshSceneHideNode hid. */
void meshSceneShowNode(MeshScene *meshScene, s32 node) {
    s16 *nodes;
    s32 count;

    meshScene->links[node].shown = 1;
    nodes = meshScene->file->nodes;
    count = *nodes++;
    nodes += count * MESH_SCENE_NODE_HIDDEN;
    nodes[node] = 0;
}

/* the links of the nodes that have collision lines (mesh_scene.h) */
List COLLISION_LINKS;
