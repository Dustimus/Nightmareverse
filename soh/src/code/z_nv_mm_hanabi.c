/*
 * Nightmareverse: MM's fireworks (En_Hanabi, MM id 0x1EB), ported as they are (zeldaret/mm,
 * ovl_En_Hanabi; mm/README.md "MM's scene layers"). Spawned by the clock tower's counterweight in the
 * tower opening (z_nv_mm_tokeidai.c), which sets how far out they burst (home.rot.x: 300 in Clock
 * Town, 900 from Termina Field); while that's set, a burst every 20-25 frames somewhere round the
 * tower (66 sparks thrown out from MM's own directions, slowing, falling, sparkling out), one of
 * six colour pairs, each lit by one of three point lights that fade over 20 frames; once it's
 * cleared the last sparks burn out and they're gone. The spark is MM's gameplay_keep sun sparkle
 * (gSunSparkleMaterialDL/ModelDL, gSun1Tex on segment 8). params & 0x1F == 1: the Termina Field
 * finale's (layer 7; not here yet). Sound: MM's NA_SE_OC_FIREWORKS (OoT has no fireworks: a bomb's blast
 * until MM's own sounds).
 */
#include "global.h"
#include "soh/frame_interpolation.h"

#define KEEP(name) ("__OTR__mm/objects/gameplay_keep/" name)
#define HANABI_SPARKS 400

typedef struct {
    u8 active;
    u8 timer;
    u8 color; // into the colour tables (step 3)
    f32 scale;
    Vec3f pos;
    f32 drag;
    Vec3f vel;
} NvMmHanabiSpark; // MM's EnHanabiStruct

typedef struct NvMmHanabi {
    Actor actor;
    s16 timer;
    NvMmHanabiSpark sparks[HANABI_SPARKS];
    LightInfo lightInfo[3];
    LightNode* lightNode[3];
    s16 lightTimer[3];
    s32 lightColor[3];
    void (*func)(struct NvMmHanabi*, PlayState*);
} NvMmHanabi;

const size_t gNvMmHanabiSize = sizeof(NvMmHanabi);

void NvMmHanabi_Draw(Actor* thisx, PlayState* play);

static Vec3s sDirections[] = {
    { 85, 14, 49 },    { 70, -70, 0 },    { 85, 14, -49 },  { 90, -32, 28 },   { 90, -32, -28 }, { 98, 16, 0 },
    { 70, 70, 0 },     { 84, 45, 26 },    { 84, 45, -26 },  { 50, -50, 70 },   { 73, -19, 64 },  { 65, -65, 38 },
    { 50, -50, -70 },  { 65, -65, -38 },  { 73, -19, -64 }, { 0, 0, -100 },    { 14, 85, -49 },  { 49, 8, -86 },
    { 8, 49, -86 },    { 57, 57, -57 },   { 45, 84, -26 },  { 27, -27, -92 },  { -50, 50, -70 }, { -27, 27, -92 },
    { -19, 73, -64 },  { -70, 70, 0 },    { 14, 85, 49 },   { -32, 90, -28 },  { -32, 90, 28 },  { 16, 98, 0 },
    { 45, 84, 26 },    { -65, 65, -38 },  { -50, 50, 70 },  { -65, 65, 38 },   { -19, 73, 64 },  { 0, 0, 100 },
    { 8, 49, 86 },     { 49, 8, 86 },     { 57, 57, 57 },   { -27, 27, 92 },   { 27, -27, 92 },  { -14, -85, -49 },
    { -14, -85, 49 },  { 32, -90, -28 },  { 32, -90, 28 },  { -16, -98, 0 },   { -70, -70, 0 },  { -45, -84, -26 },
    { -45, -84, 26 },  { 19, -73, -64 },  { 19, -73, 64 },  { -85, -14, -49 }, { -49, -8, -86 }, { -8, -49, -86 },
    { -57, -57, -57 }, { -84, -45, -26 }, { -73, 19, -64 }, { -85, -14, 49 },  { -90, 32, 28 },  { -90, 32, -28 },
    { -98, -16, 0 },   { -84, -45, 26 },  { -73, 19, 64 },  { -8, -49, 86 },   { -49, -8, 86 },  { -57, -57, 57 },
};

static u8 sPrimColors[] = { 255, 255, 200, 255, 200, 255, 200, 255, 255,
                            255, 200, 200, 200, 255, 200, 200, 200, 255 };
static u8 sEnvColors[] = { 200, 200, 0, 200, 0, 200, 0, 200, 200, 200, 0, 0, 0, 200, 0, 0, 200, 200 };

/** MM's func_80B22C80: a burst at pos, one spark per direction; its colour. */
static s32 NvMmHanabi_Burst(Vec3f* pos, NvMmHanabiSpark* s, f32 size) {
    Vec3s* dir = &sDirections[0];
    f32 speed = (Rand_ZeroFloat(0.2f) + 0.6f) * size;
    s32 color = (s32)Rand_ZeroFloat(6.0f) * 3;
    s32 i;
    s32 j;

    for (i = 0, j = 0; (j < ARRAY_COUNT(sDirections)) && (i < HANABI_SPARKS); i++, s++) {
        if (s->active == 0) {
            s->active = 1;
            s->pos = *pos;
            s->vel.x = dir->x * speed;
            s->vel.y = (dir->y * speed) + 50.0f;
            s->vel.z = dir->z * speed;
            s->scale = 1.5f * size;
            s->timer = (s32)Rand_ZeroFloat(20.0f) + 60;
            s->color = color;
            s->drag = 0.7f;
            dir++;
            j++;
        }
    }
    return color;
}

/** MM's func_80B22E0C: the sparks fly, slow, drop and flicker. */
static void NvMmHanabi_UpdateSparks(NvMmHanabiSpark* s) {
    s32 i;

    for (i = 0; i < HANABI_SPARKS; i++, s++) {
        if (s->active == 1) {
            s->pos.x += s->vel.x;
            s->pos.y += s->vel.y;
            s->pos.z += s->vel.z;
            s->vel.x *= s->drag;
            s->vel.z *= s->drag;
            s->vel.y *= s->drag;
            s->vel.y -= 1.0f;
            s->vel.x += Rand_CenteredFloat(0.8f);
            s->vel.y += Rand_CenteredFloat(0.8f);
            s->vel.z += Rand_CenteredFloat(0.8f);
            if (s->timer > 0) {
                s->timer--;
            } else {
                s->active = 0;
            }
        }
    }
}

static s32 NvMmHanabi_Count(NvMmHanabiSpark* s) {
    s32 count = 0;
    s32 i;

    for (i = 0; i < HANABI_SPARKS; i++, s++) {
        count += (s->active == 1);
    }
    return count;
}

void NvMmHanabi_Init(Actor* thisx, PlayState* play) {
    NvMmHanabi* this = (NvMmHanabi*)thisx;
    void NvMmHanabi_Wait(NvMmHanabi * this, PlayState * play);
    s32 i;

    Actor_SetScale(thisx, 1.0f);
    this->func = NvMmHanabi_Wait;
    this->timer = 0;
    for (i = 0; i < HANABI_SPARKS; i++) {
        this->sparks[i].active = 0;
    }
    for (i = 0; i < 3; i++) {
        Lights_PointNoGlowSetInfo(&this->lightInfo[i], thisx->world.pos.x, thisx->world.pos.y, thisx->world.pos.z,
                                  255, 255, 255, -1);
        this->lightNode[i] = LightContext_InsertLight(play, &play->lightCtx, &this->lightInfo[i]);
        this->lightTimer[i] = 0;
    }
}

void NvMmHanabi_Destroy(Actor* thisx, PlayState* play) {
    NvMmHanabi* this = (NvMmHanabi*)thisx;
    s32 i;

    for (i = 0; i < 3; i++) {
        LightContext_RemoveLight(play, &play->lightCtx, this->lightNode[i]);
    }
}

/** MM's func_80B234C8: each burst's light fading. */
static void NvMmHanabi_UpdateLights(NvMmHanabi* this) {
    s32 i;

    for (i = 0; i < 3; i++) {
        if (this->lightTimer[i] > 0) {
            s16 radius;

            this->lightTimer[i]--;
            if (this->lightTimer[i] == 0) {
                radius = -1;
            } else {
                radius = (this->lightTimer[i] >= 10) ? 1000 : (this->lightTimer[i] * 100);
                if (this->actor.home.rot.x >= 0x259) {
                    radius *= 2;
                }
            }
            Lights_PointSetColorAndRadius(&this->lightInfo[i], sPrimColors[this->lightColor[i]],
                                          sPrimColors[this->lightColor[i] + 1], sPrimColors[this->lightColor[i] + 2],
                                          radius);
        }
    }
}

static void NvMmHanabi_AddLight(NvMmHanabi* this, Vec3f* pos, s32 color) { // MM's func_80B235CC
    s32 i;

    for (i = 0; i < 3; i++) {
        if (this->lightTimer[i] == 0) {
            this->lightColor[i] = color;
            Lights_PointNoGlowSetInfo(&this->lightInfo[i], pos->x, pos->y, pos->z, sPrimColors[color],
                                      sPrimColors[color + 1], sPrimColors[color + 2], 1000);
            this->lightTimer[i] = 20;
            break;
        }
    }
}

/** MM's func_80B236C8: drawn; while launching, a burst every 20-25 frames round the tower. */
static void NvMmHanabi_Launch(NvMmHanabi* this, PlayState* play) {
    Vec3f pos;
    f32 dist;
    s32 color;

    this->actor.draw = NvMmHanabi_Draw;
    NvMmHanabi_UpdateLights(this);
    if (this->actor.home.rot.x == 0) {
        return;
    }
    if (this->timer > 0) {
        this->timer--;
        return;
    }
    pos = this->actor.world.pos;
    dist = Rand_ZeroFloat(200.0f) + this->actor.home.rot.x;
    pos.x += dist * Math_SinS(this->actor.home.rot.y);
    pos.y += Rand_CenteredFloat(300.0f);
    pos.z += dist * Math_CosS(this->actor.home.rot.y);
    color = NvMmHanabi_Burst(&pos, this->sparks, (this->actor.home.rot.x > 0x258) ? 2.0f : 1.0f);
    this->actor.home.rot.y += (s16)((Rand_ZeroFloat(40.0f) + 80.0f) * 256.0f);
    this->timer = (s32)Rand_ZeroFloat(5.0f) + 20;
    Audio_PlayActorSound2(&this->actor, NA_SE_IT_BOMB_EXPLOSION); // (MM's NA_SE_OC_FIREWORKS: OoT has none)
    NvMmHanabi_AddLight(this, &pos, color);
}

static void NvMmHanabi_BurnOut(NvMmHanabi* this, PlayState* play) { // MM's func_80B23894
    NvMmHanabi_Launch(this, play);
    if (NvMmHanabi_Count(this->sparks) == 0) {
        Actor_Kill(&this->actor);
    }
}

static void NvMmHanabi_Launching(NvMmHanabi* this, PlayState* play) { // MM's func_80B238D4
    NvMmHanabi_Launch(this, play);
    if (this->actor.home.rot.x == 0) {
        this->func = NvMmHanabi_BurnOut;
    }
}

void NvMmHanabi_Wait(NvMmHanabi* this, PlayState* play) { // MM's func_80B23910: until told how far
    if (this->actor.home.rot.x != 0) {
        this->func = NvMmHanabi_Launching;
    }
}

void NvMmHanabi_Update(Actor* thisx, PlayState* play) {
    NvMmHanabi* this = (NvMmHanabi*)thisx;

    this->func(this, play);
    NvMmHanabi_UpdateSparks(this->sparks);
}

void NvMmHanabi_Draw(Actor* thisx, PlayState* play) {
    NvMmHanabi* this = (NvMmHanabi*)thisx;
    NvMmHanabiSpark* s = this->sparks;
    u8 lastColor = 0xFF;
    s32 i;

    Matrix_Push();
    OPEN_DISPS(play->state.gfxCtx);
    Gfx_SetupDL_25Xlu(play->state.gfxCtx);
    POLY_XLU_DISP = Gfx_SetupDL(POLY_XLU_DISP, 20);
    gSPSegment(POLY_XLU_DISP++, 0x08, KEEP("gSun1Tex"));
    gSPDisplayList(POLY_XLU_DISP++, KEEP("gSunSparkleMaterialDL"));
    for (i = 0; i < HANABI_SPARKS; i++, s++) {
        if (s->active != 1) {
            continue;
        }
        FrameInterpolation_RecordOpenChild(s, i);
        Matrix_Translate(s->pos.x, s->pos.y, s->pos.z, MTXMODE_NEW);
        Matrix_ReplaceRotation(&play->billboardMtxF);
        if (s->timer < 40) {
            Matrix_Scale(s->scale * 0.025f * s->timer, s->scale * 0.025f * s->timer, 1.0f, MTXMODE_APPLY);
        } else {
            Matrix_Scale(s->scale, s->scale, 1.0f, MTXMODE_APPLY);
        }
        Matrix_RotateZ(BINANG_TO_RAD((s16)(play->gameplayFrames * 4864)), MTXMODE_APPLY);
        gSPMatrix(POLY_XLU_DISP++, MATRIX_NEWMTX(play->state.gfxCtx), G_MTX_NOPUSH | G_MTX_LOAD | G_MTX_MODELVIEW);
        if (lastColor != s->color) {
            gDPPipeSync(POLY_XLU_DISP++);
            gDPSetEnvColor(POLY_XLU_DISP++, sEnvColors[s->color], sEnvColors[s->color + 1], sEnvColors[s->color + 2],
                           255);
            lastColor = s->color;
        }
        gDPSetPrimColor(POLY_XLU_DISP++, 0, 0, sPrimColors[s->color], sPrimColors[s->color + 1],
                        sPrimColors[s->color + 2], (s->timer < 6) ? (s->timer * 50) : 255);
        gSPDisplayList(POLY_XLU_DISP++, KEEP("gSunSparkleModelDL"));
        FrameInterpolation_RecordCloseChild();
    }
    CLOSE_DISPS(play->state.gfxCtx);
    Matrix_Pop();
}
