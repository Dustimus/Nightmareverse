/*
 * Nightmareverse: MM's horse-jumping fences (Bg_Umajump, MM id 0x07C), ported closely (mm/README.md "The
 * field's scenery"). Types 1 and 3-6 are the ranch's and Milk Road's fences (object_umajump, its two
 * collision meshes): 1 bobs, 3 gives way to a signpost (MM's En_Kanban 0x3E) once Link has Epona's Song,
 * 4-6 are walls only, 5 and 6 standing by whether the ranch was defended against the aliens. Type 2 draws
 * nothing: in Romani Ranch it starts the cutscene of first seeing Epona; anywhere else (Termina Field's
 * one) it does nothing, as in MM.
 * Not yet (mm/BACKLOG.md): type 2's ranch cutscene (Romani Ranch and its En_Horse aren't in).
 */
#include "global.h"

#define UMAJUMP(name) ((void*)("__OTR__mm/objects/object_umajump/" name))

s32 NvMmActor_Id(s32 mmId);
s32 NvMm_CheckWeekEvent(s32 flag);
s32 NvMmClock_Day(void);
s32 NvMmClock_IsNight(void);
u16 NvMmClock_Time(void);
s32 NvMmItem_HasQuest(s32 quest);

#define MM_EN_KANBAN 0x0A8
#define MM_QUEST_SONG_EPONA 0x0E
#define WEEKEVENTREG_DEFENDED_AGAINST_ALIENS ((22 << 8) | 0x01)
#define MM_CLOCK_TIME(hr, min) ((s32)(((hr) * 60 + (min)) * 0x10000 / (24 * 60)))

#define BG_UMAJUMP_GET_PATH_INDEX(thisx) (((thisx)->params >> 8) & 0xFF)
#define BG_UMAJUMP_GET_TYPE(thisx) ((thisx)->params & 0xFF)

typedef enum {
    BG_UMAJUMP_TYPE_1 = 1,
    BG_UMAJUMP_TYPE_2,
    BG_UMAJUMP_TYPE_3,
    BG_UMAJUMP_TYPE_4,
    BG_UMAJUMP_TYPE_5,
    BG_UMAJUMP_TYPE_6
} BgUmaJumpType;

struct NvMmUmajump;
typedef void (*NvMmUmajumpActionFunc)(struct NvMmUmajump*, PlayState*);

typedef struct NvMmUmajump {
    DynaPolyActor dyna;
    NvMmUmajumpActionFunc actionFunc;
    union {
        s32 rotationTimer; // y bob
        s32 pathIndex;
    };
    s32 hasSoundPlayed;
    Actor* horse;
    s32 meshDeleted; // (MM deletes the mesh but keeps its bgId: drawn on, never loaded again; deleted once here)
} NvMmUmajump;

const size_t gNvMmUmajumpSize = sizeof(NvMmUmajump);

void NvMmUmajump_Draw(Actor* thisx, PlayState* play);
static void NvMmUmajump_Update2(Actor* thisx, PlayState* play);

static InitChainEntry sInitChain[] = {
    ICHAIN_F32(uncullZoneScale, 1200, ICHAIN_CONTINUE),
    ICHAIN_F32(uncullZoneDownward, 300, ICHAIN_CONTINUE),
    ICHAIN_VEC3F_DIV1000(scale, 100, ICHAIN_STOP),
};

static void NvMmUmajump_LoadMesh(NvMmUmajump* this, PlayState* play, void* colPath) {
    CollisionHeader* colHeader = NULL;

    CollisionHeader_GetVirtual(colPath, &colHeader);
    this->dyna.bgId = DynaPoly_SetBgActor(play, &play->colCtx.dyna, &this->dyna.actor, colHeader);
}

static s32 NvMmUmajump_AliensNight(void) {
    // MM: day 2's night, 5:30-6:00 (the field's fence stands then whether or not the ranch was defended)
    u16 time = NvMmClock_Time();

    return (NvMmClock_Day() == 2) && NvMmClock_IsNight() && (time >= MM_CLOCK_TIME(5, 30)) &&
           (time <= MM_CLOCK_TIME(6, 0));
}

/** MM's DynaPoly_DisableFloorCollision (OoT has none: z_bgcheck.c reads MM's flag, 0x20, with a hook). */
static void NvMmUmajump_DisableFloorCollision(PlayState* play, DynaCollisionContext* dyna, s32 bgId) {
    if (DynaPoly_IsBgIdBgActor(bgId)) {
        dyna->bgActorFlags[bgId] |= 0x20;
        dyna->bitFlag |= DYNAPOLY_INVALIDATE_LOOKUP;
    }
}

static void NvMmUmajump_Bob(NvMmUmajump* this, PlayState* play) {
    if (this->rotationTimer >= 90) {
        this->rotationTimer = 0;
    }

    this->rotationTimer++;
    this->dyna.actor.shape.yOffset =
        Math_SinS((this->rotationTimer / 90.0f) * 0x10000) * (20.0f / this->dyna.actor.scale.y);
}

static void NvMmUmajump_SpawnSign(NvMmUmajump* this, PlayState* play) {
    Actor_Spawn(&play->actorCtx, play, NvMmActor_Id(MM_EN_KANBAN), this->dyna.actor.world.pos.x,
                this->dyna.actor.world.pos.y, this->dyna.actor.world.pos.z, this->dyna.actor.shape.rot.x,
                this->dyna.actor.shape.rot.y, this->dyna.actor.shape.rot.z, 0x3E);
    Actor_Kill(&this->dyna.actor);
}

void NvMmUmajump_Init(Actor* thisx, PlayState* play) {
    NvMmUmajump* this = (NvMmUmajump*)thisx;

    Actor_ProcessInitChain(thisx, sInitChain);

    this->actionFunc = NULL;
    this->horse = NULL;
    this->hasSoundPlayed = false;
    this->meshDeleted = false;
    this->dyna.bgId = BGACTOR_NEG_ONE;

    DynaPolyActor_Init(&this->dyna, 0);

    this->pathIndex = BG_UMAJUMP_GET_PATH_INDEX(thisx);
    thisx->params = BG_UMAJUMP_GET_TYPE(thisx);

    if (thisx->params == BG_UMAJUMP_TYPE_2) {
        // MM: in Romani Ranch (not yet in), before Epona's Song, the cutscene of first seeing her; else nothing
        thisx->update = Actor_Noop;
        return;
    }

    if ((thisx->params == BG_UMAJUMP_TYPE_3) && NvMmItem_HasQuest(MM_QUEST_SONG_EPONA)) {
        NvMmUmajump_SpawnSign(this, play);
        return;
    }

    // (MM's BgUmajump_Update, once object_umajump is in: drawn by path here, so at once)
    thisx->draw = NvMmUmajump_Draw;

    if (thisx->params == BG_UMAJUMP_TYPE_5) {
        if (NvMm_CheckWeekEvent(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS)) {
            NvMmUmajump_LoadMesh(this, play, UMAJUMP("object_umajump_Colheader_001558"));
        }
    } else if (thisx->params == BG_UMAJUMP_TYPE_6) {
        if (!NvMm_CheckWeekEvent(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS) || NvMmUmajump_AliensNight()) {
            NvMmUmajump_LoadMesh(this, play, UMAJUMP("object_umajump_Colheader_001558"));
        }
    } else if ((thisx->params == BG_UMAJUMP_TYPE_4) || (thisx->params == BG_UMAJUMP_TYPE_3)) {
        NvMmUmajump_LoadMesh(this, play, UMAJUMP("object_umajump_Colheader_001558"));
    } else {
        NvMmUmajump_LoadMesh(this, play, UMAJUMP("object_umajump_Colheader_001438"));
    }

    if (thisx->params == BG_UMAJUMP_TYPE_1) {
        this->rotationTimer = 0;
        this->actionFunc = NvMmUmajump_Bob;
        thisx->update = NvMmUmajump_Update2;
    } else if (thisx->params == BG_UMAJUMP_TYPE_3) {
        thisx->update = NvMmUmajump_Update2;
    } else if ((thisx->params == BG_UMAJUMP_TYPE_5) || (thisx->params == BG_UMAJUMP_TYPE_6)) {
        NvMmUmajump_DisableFloorCollision(play, &play->colCtx.dyna, this->dyna.bgId);
        thisx->update = NvMmUmajump_Update2;
    } else if (thisx->params == BG_UMAJUMP_TYPE_4) {
        NvMmUmajump_DisableFloorCollision(play, &play->colCtx.dyna, this->dyna.bgId);
        thisx->update = Actor_Noop;
    } else {
        thisx->update = Actor_Noop;
    }
}

void NvMmUmajump_Destroy(Actor* thisx, PlayState* play) {
    NvMmUmajump* this = (NvMmUmajump*)thisx;

    if (!this->meshDeleted) {
        DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
    }
}

void NvMmUmajump_Update(Actor* thisx, PlayState* play) {
    // (replaced in Init: MM's waits here for object_umajump, which is drawn by path)
}

static void NvMmUmajump_Update2(Actor* thisx, PlayState* play) {
    NvMmUmajump* this = (NvMmUmajump*)thisx;

    if (this->actionFunc != NULL) {
        this->actionFunc(this, play);
    }

    if ((thisx->params == BG_UMAJUMP_TYPE_3) && NvMmItem_HasQuest(MM_QUEST_SONG_EPONA)) {
        NvMmUmajump_SpawnSign(this, play);
        return;
    }

    if (thisx->params == BG_UMAJUMP_TYPE_5) {
        if ((this->dyna.bgId == BGACTOR_NEG_ONE) && NvMm_CheckWeekEvent(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS)) {
            NvMmUmajump_LoadMesh(this, play, UMAJUMP("object_umajump_Colheader_001558"));
        } else if ((this->dyna.bgId != BGACTOR_NEG_ONE) &&
                   !NvMm_CheckWeekEvent(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS)) {
            if (!this->meshDeleted) {
                DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
                this->meshDeleted = true;
            }
        }
    } else if (thisx->params == BG_UMAJUMP_TYPE_6) {
        if ((this->dyna.bgId == BGACTOR_NEG_ONE) &&
            (!NvMm_CheckWeekEvent(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS) || NvMmUmajump_AliensNight())) {
            NvMmUmajump_LoadMesh(this, play, UMAJUMP("object_umajump_Colheader_001558"));
        } else if ((this->dyna.bgId != BGACTOR_NEG_ONE) && NvMm_CheckWeekEvent(WEEKEVENTREG_DEFENDED_AGAINST_ALIENS) &&
                   !NvMmUmajump_AliensNight()) {
            if (!this->meshDeleted) {
                DynaPoly_DeleteBgActor(play, &play->colCtx.dyna, this->dyna.bgId);
                this->meshDeleted = true;
            }
        }
    }
}

void NvMmUmajump_Draw(Actor* thisx, PlayState* play) {
    NvMmUmajump* this = (NvMmUmajump*)thisx;

    if (this->dyna.bgId != BGACTOR_NEG_ONE) {
        Gfx_DrawDListOpa(play, (Gfx*)UMAJUMP("gHorseJumpFenceDL"));
    }
}
