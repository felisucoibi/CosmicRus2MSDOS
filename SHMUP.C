/* COSMIC RUSH 2 8086 - MS-DOS VGA Shooter
 *
 * Copyright (C) 2025 felisuco.com
 *
 * Este programa es software libre. Se permite su redistribución y/o
 * modificación bajo los términos de la Licencia Pública General de GNU
 * (GNU GPL), versión 3, publicada por la Free Software Foundation, o
 * cualquier versión posterior que la sustituya.
 *
 * Este programa se distribuye con la intención de que resulte útil,
 * pero SIN NINGÚN TIPO DE GARANTÍA, ni explícita ni implícita, incluida
 * entre otras la de COMERCIABILIDAD o ADECUACIÓN A UN FIN CONCRETO.
 * Consulta la Licencia Pública General de GNU para más detalles.
 *
 * Junto con este programa deberías haber recibido una copia de la
 * Licencia Pública General de GNU. Si no ha sido así, puedes verla en:
 * <https://www.gnu.org/licenses/>.
 *
 * Descripción:
 *   Using direct keyboard port reading for real-time input
 *   VGA Mode 13h (320x200, 256 colors)
 *   Compatible: 8086+ / VGA / 512KB RAM
 *
 * Compile:
 *   wcl -bcl=dos -l=dos -i=<watcom>/h -fe=SHMUP.EXE SHMUP.C
 */

#include <stdio.h>
#include <stdlib.h>
#include <dos.h>
#include <time.h>
#include <mem.h>
#include <malloc.h>
#include <math.h>
#include <conio.h>
#include <i86.h>
#include <string.h>

#define SCREEN_WIDTH 320
#define SCREEN_HEIGHT 200
#define MAX_BULLETS 50
#define MAX_MISSILES 15
#define MAX_ENEMIES 35
#define MAX_PARTICLES 100
#define MAX_TRAIL 15
#define MAX_POWERUPS 5
#define MAX_FLOATING_TEXT 10

/* VGA Memory */
unsigned char far *VGA = (unsigned char far *)0xA0000000L;

/* Double buffer - use far pointer to avoid segment limits */
unsigned char far *buffer = NULL;

/* Keyboard ports */
#define KBD_DATA_PORT 0x60
#define KBD_CTRL_PORT 0x64

/* Scancode defines */
#define SC_ESC      0x01
#define SC_ENTER    0x1C
#define SC_SPACE    0x39
#define SC_UP       0x48
#define SC_DOWN     0x50
#define SC_LEFT     0x4B
#define SC_RIGHT    0x4D
#define SC_W        0x11
#define SC_A        0x1E
#define SC_S        0x1F
#define SC_D        0x20
#define SC_Q        0x10

/* Keyboard state array - direct hardware tracking */
volatile unsigned char keys[128];

/* Original keyboard interrupt handler */
void (__interrupt __far *old_keyboard_handler)();

/* Custom keyboard interrupt handler */
void __interrupt __far new_keyboard_handler() {
    unsigned char scancode;

    /* Read scancode from keyboard port */
    scancode = inp(KBD_DATA_PORT);

    /* Update key state */
    if (scancode & 0x80) {
        /* Key released (bit 7 set) */
        keys[scancode & 0x7F] = 0;
    } else {
        /* Key pressed */
        keys[scancode] = 1;
    }

    /* Send EOI to PIC */
    outp(0x20, 0x20);
}

/* Install keyboard handler */
void install_keyboard(void) {
    int i;

    /* Clear key states */
    for (i = 0; i < 128; i++) {
        keys[i] = 0;
    }

    /* Save old handler */
    old_keyboard_handler = _dos_getvect(0x09);

    /* Install new handler */
    _dos_setvect(0x09, new_keyboard_handler);
}

/* Restore keyboard handler */
void restore_keyboard(void) {
    _dos_setvect(0x09, old_keyboard_handler);
}

/* ========== PC SPEAKER SOUND FUNCTIONS ========== */
#define SPEAKER_PORT 0x61
#define TIMER_CTRL 0x43
#define TIMER_DATA 0x42

/* Background music system */
typedef struct {
    int freq;
    int duration;
} Note;

/* Music Track 1: Cosmic Launch - ABC notation converted to frequencies
 * T:Cosmic Launch, M:4/4, L:1/8, Q:1/4=120, K:C
 * At 120 BPM: quarter note = 500ms, eighth note = 250ms
 */
/* Music Track 1: Cosmic Launch - Original intro music
 * Energetic and upbeat theme for space shooter action!
 * Tempo: 120 BPM
 */
Note gameplayMusic[] = {
    /* Bar 1: C E G E C | (all eighth notes) */
    {523, 250},  /* C */
    {659, 250},  /* E */
    {784, 250},  /* G */
    {659, 250},  /* E */
    {523, 250},  /* C */
    {0, 250},    /* Rest (padding bar) */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 2: G B c B G | */
    {392, 250},  /* G */
    {494, 250},  /* B */
    {523, 250},  /* c (middle C) */
    {494, 250},  /* B */
    {392, 250},  /* G */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 3: A C D C A | */
    {440, 250},  /* A */
    {523, 250},  /* C */
    {587, 250},  /* D */
    {523, 250},  /* C */
    {440, 250},  /* A */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 4: G A B2 | (B is quarter note = 500ms) */
    {392, 250},  /* G */
    {440, 250},  /* A */
    {494, 500},  /* B (quarter note) */
    {0, 500},    /* Rest */

    /* Bar 5: C D F A G | */
    {523, 250},  /* C */
    {587, 250},  /* D */
    {698, 250},  /* F */
    {440, 250},  /* A */
    {392, 250},  /* G */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 6: G F D G B | */
    {392, 250},  /* G */
    {698, 250},  /* F */
    {587, 250},  /* D */
    {392, 250},  /* G */
    {494, 250},  /* B */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 7: A C E G E | */
    {440, 250},  /* A */
    {523, 250},  /* C */
    {659, 250},  /* E */
    {392, 250},  /* G */
    {659, 250},  /* E */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 8: D F G2 | (G is quarter note) */
    {587, 250},  /* D */
    {698, 250},  /* F */
    {392, 500},  /* G (quarter note) */
    {0, 500},    /* Rest */

    /* Bar 9: C E G c2 | (c is quarter note, c = high C) */
    {523, 250},  /* C */
    {659, 250},  /* E */
    {784, 250},  /* G */
    {1047, 500}, /* c (high C, quarter note) */
    {0, 250},    /* Rest */

    /* Bar 10: B G A F | */
    {494, 250},  /* B */
    {392, 250},  /* G */
    {440, 250},  /* A */
    {698, 250},  /* F */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 11: A C D E F | */
    {440, 250},  /* A */
    {523, 250},  /* C */
    {587, 250},  /* D */
    {659, 250},  /* E */
    {698, 250},  /* F */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */
    {0, 250},    /* Rest */

    /* Bar 12: G B c2 | (c is quarter note, high C) */
    {392, 250},  /* G */
    {494, 250},  /* B */
    {1047, 500}, /* c (high C, quarter note) */
    {0, 500},    /* Rest */
    {0, 500}     /* Final rest before loop */
};

/* BACKUP - Swan Lake theme (uncomment to use)
Note gameplayMusic_SWAN_LAKE[] = {
    {494, 600}, {0, 100}, {587, 400}, {0, 50}, {523, 400}, {0, 50}, {494, 500}, {0, 100},
    {440, 600}, {0, 100}, {494, 400}, {0, 50}, {440, 400}, {0, 50}, {392, 500}, {0, 150},
    {370, 500}, {0, 75}, {392, 400}, {0, 50}, {440, 500}, {0, 75}, {494, 600}, {0, 100},
    {587, 700}, {0, 100}, {523, 400}, {0, 50}, {494, 600}, {0, 150},
    {587, 400}, {0, 50}, {659, 400}, {0, 50}, {698, 500}, {0, 75}, {659, 400}, {0, 50}, {587, 500}, {0, 100},
    {523, 400}, {0, 50}, {587, 400}, {0, 50}, {523, 400}, {0, 50}, {494, 600}, {0, 150},
    {494, 650}, {0, 100}, {587, 450}, {0, 50}, {523, 450}, {0, 50}, {494, 550}, {0, 100},
    {440, 600}, {0, 100}, {392, 500}, {0, 75}, {370, 600}, {0, 150},
    {587, 500}, {0, 75}, {659, 500}, {0, 75}, {698, 700}, {0, 100},
    {784, 800}, {0, 150}, {698, 500}, {0, 75}, {659, 500}, {0, 75},
    {587, 600}, {0, 100}, {523, 500}, {0, 75}, {494, 800}, {0, 200},
    {440, 600}, {0, 100}, {494, 900}, {0, 300}
};
*/

/* Music Track 3: Wagner's "Ride of the Valkyries" (1870)
 * Tempo: Vivace (140 BPM) - Epic victory theme!
 * Famous dramatic opening from Die Walküre
 * Key: B minor (transposed to A minor for PC speaker)
 * Public domain (Wagner died 1883)
 */
Note victoryMusic[] = {
    /* Iconic opening gallop rhythm */
    {659, 200},  /* E */
    {659, 200},  /* E */
    {659, 200},  /* E */
    {523, 400},  /* C - strong */
    {659, 200},  /* E */
    {784, 600},  /* G - held */
    {0, 100},    /* Breath */

    /* Second phrase - ascending */
    {659, 200},  /* E */
    {659, 200},  /* E */
    {659, 200},  /* E */
    {523, 400},  /* C */
    {659, 200},  /* E */
    {880, 600},  /* A - higher! */
    {0, 100},

    /* Dramatic descent */
    {880, 300},  /* A */
    {784, 300},  /* G */
    {659, 300},  /* E */
    {523, 400},  /* C */
    {0, 100},

    /* Powerful ascending run */
    {440, 250},  /* A */
    {523, 250},  /* C */
    {659, 250},  /* E */
    {784, 250},  /* G */
    {880, 500},  /* A - peak! */
    {0, 100},

    /* Main theme - heroic and driving */
    {659, 200},  /* E */
    {784, 200},  /* G */
    {880, 200},  /* A */
    {988, 300},  /* B - emphasized */
    {880, 200},  /* A */
    {784, 300},  /* G */
    {0, 100},

    /* Epic gallop continues */
    {659, 200},  /* E */
    {659, 200},  /* E */
    {784, 200},  /* G */
    {880, 400},  /* A */
    {784, 200},  /* G */
    {659, 400},  /* E */
    {0, 100},

    /* Soaring high notes */
    {1047, 300}, /* High C! */
    {988, 250},  /* B */
    {880, 250},  /* A */
    {784, 300},  /* G */
    {659, 400},  /* E - resolve */
    {0, 150},

    /* Triumphant fanfare */
    {880, 250},  /* A */
    {880, 250},  /* A */
    {988, 250},  /* B */
    {1047, 500}, /* C - glorious! */
    {0, 100},

    /* Driving rhythm */
    {784, 200},  /* G */
    {880, 200},  /* A */
    {784, 200},  /* G */
    {659, 300},  /* E */
    {523, 300},  /* C */
    {0, 100},

    /* Climax - rapid ascending */
    {659, 150},  /* E */
    {784, 150},  /* G */
    {880, 150},  /* A */
    {988, 150},  /* B */
    {1047, 600}, /* C - peak triumph! */
    {0, 100},

    /* Power chords (arpeggios) */
    {1047, 200}, /* C */
    {880, 200},  /* A */
    {659, 200},  /* E */
    {880, 400},  /* A - strong */
    {0, 100},

    /* Final gallop */
    {659, 200},  /* E */
    {784, 200},  /* G */
    {880, 300},  /* A */
    {988, 300},  /* B */
    {1047, 700}, /* C - VICTORY! */
    {0, 200}     /* Breath before loop */
};

/* Music Track 2: Erik Satie's "Gymnopédie No. 3" (1888)
 * Lent et grave (Slow and solemn) - Expressive shop version!
 * Tempo: 120 BPM with varied note lengths and expressive pauses
 * Key: A minor, Time: 3/4
 */
Note shopMusic[] = {
    /* Opening phrase - gentle and flowing */
    {440, 400},  /* A - held */
    {0, 50},     /* Breath */
    {523, 250},  /* C - short */
    {0, 50},
    {659, 450},  /* E - emphasized */
    {0, 100},    /* Longer pause */
    {523, 300},  /* C */
    {0, 50},

    /* Second phrase - connected */
    {440, 350},  /* A */
    {392, 250},  /* G - quick */
    {0, 50},
    {440, 300},  /* A */
    {0, 50},
    {523, 400},  /* C - held */
    {0, 150},    /* Phrase end */

    /* Rising melody */
    {587, 300},  /* D */
    {0, 50},
    {659, 350},  /* E */
    {0, 50},
    {587, 250},  /* D - lighter */
    {0, 50},
    {523, 400},  /* C - resolves */
    {0, 100},

    /* Descending with feeling */
    {494, 350},  /* B */
    {0, 50},
    {440, 300},  /* A */
    {392, 250},  /* G - quick */
    {0, 50},
    {440, 450},  /* A - held for emotion */
    {0, 200},    /* Long pause - end of section */

    /* Variation - brighter, higher register */
    {659, 400},  /* E - bright */
    {0, 50},
    {784, 300},  /* G */
    {0, 50},
    {880, 500},  /* A - soaring! */
    {0, 100},
    {784, 300},  /* G */
    {0, 50},

    {659, 350},  /* E */
    {0, 50},
    {587, 250},  /* D - quick */
    {0, 50},
    {659, 400},  /* E */
    {0, 50},
    {523, 350},  /* C */
    {0, 150},

    /* Climbing sequence */
    {494, 300},  /* B */
    {523, 300},  /* C */
    {587, 300},  /* D */
    {0, 50},
    {659, 450},  /* E - arrival */
    {0, 200},    /* Breathe */

    /* Bridge - contemplative */
    {698, 400},  /* F - unexpected color */
    {0, 100},
    {659, 300},  /* E */
    {0, 50},
    {587, 300},  /* D */
    {0, 50},
    {523, 400},  /* C - settling */
    {0, 100},

    {494, 350},  /* B */
    {0, 50},
    {440, 300},  /* A */
    {0, 50},
    {523, 350},  /* C */
    {587, 400},  /* D - held */
    {0, 150},

    /* Return - familiar and warm */
    {440, 400},  /* A */
    {0, 50},
    {523, 250},  /* C */
    {0, 50},
    {659, 400},  /* E */
    {0, 100},
    {523, 300},  /* C */
    {0, 50},

    {440, 350},  /* A */
    {392, 250},  /* G */
    {0, 50},
    {440, 300},  /* A */
    {0, 50},
    {523, 450},  /* C */
    {0, 150},

    /* Final phrase - peaceful resolution */
    {587, 350},  /* D - gentle */
    {0, 50},
    {523, 300},  /* C */
    {0, 50},
    {494, 300},  /* B */
    {0, 50},
    {440, 400},  /* A */
    {0, 100},

    {392, 300},  /* G */
    {0, 50},
    {440, 350},  /* A */
    {0, 100},
    {330, 600},  /* E (low) - final, sustained */
    {0, 300}     /* Long rest before loop */
};

/* Music system variables */
Note *currentMusicTrack = gameplayMusic;  /* Pointer to active track */
int currentMusicLength = sizeof(gameplayMusic) / sizeof(Note);
int currentNote = 0;
clock_t noteStartTime = 0;
int musicPlaying = 0;

/* Function prototypes */
void speakerOff(void);

void speakerOn(int freq) {
    unsigned int divisor;
    unsigned char tmp;

    if (freq == 0) {
        speakerOff();
        return;
    }

    divisor = 1193180 / freq;
    outp(TIMER_CTRL, 0xB6);
    outp(TIMER_DATA, (unsigned char)(divisor & 0xFF));
    outp(TIMER_DATA, (unsigned char)(divisor >> 8));

    tmp = inp(SPEAKER_PORT);
    outp(SPEAKER_PORT, tmp | 3);
}

void speakerOff(void) {
    outp(SPEAKER_PORT, inp(SPEAKER_PORT) & 0xFC);
}

void updateMusic(void) {
    clock_t currentTime = clock();
    int elapsed;

    if (!musicPlaying) return;

    elapsed = (int)((currentTime - noteStartTime) * 1000 / CLOCKS_PER_SEC);

    if (elapsed >= currentMusicTrack[currentNote].duration) {
        currentNote++;
        if (currentNote >= currentMusicLength) {
            currentNote = 0;
        }
        noteStartTime = currentTime;
        speakerOn(currentMusicTrack[currentNote].freq);
    }
}

void setMusicTrack(Note *track, int length) {
    int wasPlaying = musicPlaying;

    /* Stop current music */
    if (musicPlaying) {
        stopMusic();
    }

    /* Switch to new track */
    currentMusicTrack = track;
    currentMusicLength = length;
    currentNote = 0;

    /* Restart if was playing */
    if (wasPlaying) {
        noteStartTime = clock();
        musicPlaying = 1;
        speakerOn(currentMusicTrack[0].freq);
    }
}

void startMusic(void) {
    currentNote = 0;
    noteStartTime = clock();
    musicPlaying = 1;
    speakerOn(currentMusicTrack[0].freq);
}

void stopMusic(void) {
    musicPlaying = 0;
    speakerOff();
}

void playTone(int freq, int duration_ms) {
    unsigned int divisor;
    unsigned char tmp;
    int wasMusicPlaying = musicPlaying;

    /* Pause music for sound effect */
    if (musicPlaying) {
        speakerOff();
        musicPlaying = 0;
    }

    if (freq == 0) {
        delay(duration_ms);
    } else {
        divisor = 1193180 / freq;
        outp(TIMER_CTRL, 0xB6);
        outp(TIMER_DATA, (unsigned char)(divisor & 0xFF));
        outp(TIMER_DATA, (unsigned char)(divisor >> 8));

        tmp = inp(SPEAKER_PORT);
        if (tmp != (tmp | 3)) {
            outp(SPEAKER_PORT, tmp | 3);
        }

        delay(duration_ms);
        speakerOff();
    }

    /* Resume music */
    if (wasMusicPlaying) {
        musicPlaying = 1;
        noteStartTime = clock();
        speakerOn(currentMusicTrack[currentNote].freq);
    }
}

void soundShoot(void) {
    /* Very short shoot sound - 8ms to minimize blocking */
    playTone(1200, 8);
}

void soundExplosion(void) {
    /* Ultra-short explosion sound to avoid animation freeze */
    /* Just 3 very quick descending tones - total ~15ms */
    playTone(1000, 5);
    playTone(800, 5);
    playTone(600, 5);
}

void soundHit(void) {
    /* Short hit sound - total ~12ms */
    playTone(600, 6);
    playTone(300, 6);
}

void soundEnemyShoot(void) {
    playTone(400, 8);
}

void soundGameOver(void) {
    playTone(600, 150);
    delay(30);
    playTone(500, 150);
    delay(30);
    playTone(400, 150);
    delay(30);
    playTone(300, 300);
}

/* ========== GAME STRUCTURES ========== */

typedef struct {
    int x, y;
    int width, height;
    int speed;
    int health;
    long score;  /* Long for large scores (up to 2 billion) */
    int shoot_cooldown;
} Player;

typedef struct {
    int x, y;
    int vx, vy;
    int active;
    int is_player;
    unsigned char color;
} Bullet;

typedef struct {
    int x, y;
    int vx, vy;
    int active;
    int damage;
    int width, height;
    unsigned char color;
    int target_index;  /* Index of targeted enemy (-1 if no target) */
    int life_time;  /* Frames alive */
    int trail_timer;  /* Timer for trail particles */
} Missile;

typedef struct {
    int x, y;
    int width, height;
    int vx, vy;
    int health;
    int active;
    int type;  /* 0=basic, 1=fighter, 2=bomber, 3=kamikaze, 4=tank, 5=elite, 6=nightmare */
    int shoot_timer;
    unsigned char color;
    int move_pattern;  /* Movement pattern: 0=straight, 1=sine, 2=zigzag */
    int pattern_timer;  /* Timer for pattern animation */
} Enemy;

typedef struct {
    int x, y;
    int vx, vy;
    int life;
    unsigned char color;
    int active;
} Particle;

typedef struct {
    int x, y;
    int speed;
    unsigned char color;
} Star;

typedef struct {
    int x, y;
    int vx, vy;
    int life;
    int exploded;
    unsigned char color;
    int active;
} Firework;

typedef struct {
    int x, y;
    int type;  /* 0=health, 1=invincibility, 2=spread shot */
    int active;
    int animation_timer;
} Powerup;

typedef struct {
    int x, y;
    int life;
} TrailPoint;

typedef struct {
    int x, y;
    int vy;  /* Vertical velocity (floats upward) */
    int life;  /* Frames remaining */
    int value;  /* Points value to display */
    unsigned char color;
    int active;
} FloatingText;

typedef struct {
    int x, y;
    int width, height;
    int health;
    int max_health;
    int active;
    int vy;  /* Vertical movement */
    int shoot_timer;
    int movement_timer;
    int entering;  /* Boss entering from right */
    int phase;  /* Boss phase (1-3) based on health */
    int attack_pattern;  /* Current attack pattern */
    int shield_active;  /* Shield protection */
    int shield_timer;  /* Shield regeneration timer */
    int special_attack_timer;  /* Timer for special attacks */
    int special_attack_charging;  /* 1 = charging, 0 = not charging */
    int special_attack_charge_time;  /* How long to charge */
} Boss;

/* Global game state */
Player player;
Bullet bullets[MAX_BULLETS];
Missile missiles[MAX_MISSILES];
Enemy enemies[MAX_ENEMIES];
Particle particles[MAX_PARTICLES];
Powerup powerups[MAX_POWERUPS];
TrailPoint trail[MAX_TRAIL];
Boss boss;
FloatingText floating_texts[MAX_FLOATING_TEXT];
int trail_index = 0;
int screen_shake_timer = 0;
int screen_shake_intensity = 2;  /* Default intensity */
int screen_shake_x = 0;
int screen_shake_y = 0;
Star stars[100];
Firework fireworks[20];  /* Firework rockets */
Particle firework_particles[200];  /* Explosion particles */
int scroll_offset = 0;
int enemy_spawn_timer = 0;
int powerup_spawn_timer = 0;
int game_over = 0;
int quit_to_menu = 0;  /* ESC pressed - quit all stages */
int frame_count = 0;
int continues_remaining = 3;
int show_continue_screen = 0;

/* Player powerup states */
int player_invincible = 0;
int invincibility_timer = 0;
int spread_shot_active = 0;
int spread_shot_timer = 0;

/* Game timer */
clock_t game_start_time = 0;
int game_elapsed_seconds = 0;

/* Boss system */
int boss_spawn_time = 60;  /* Boss appears after 60 seconds */
int boss_defeated = 0;

/* Stage system (6 stages total) */
int current_stage = 1;
int max_stage = 6;
int stage_complete = 0;

/* Upgrade shop variables */
int shop_active = 0;
int shop_selected = 0;  /* 0-7 for upgrades, 8 for continue */
int max_health_upgrades = 0;  /* Count of health upgrades purchased */

/* Permanent upgrades */
int auto_fire_upgrade = 0;     /* Auto fire when holding space */
int spread_shot_upgrade = 0;   /* Spread shot always active */
int damage_upgrade = 0;        /* +20% damage (bullets do 6 instead of 5) */
int fire_rate_upgrade = 0;     /* Faster shooting (level 0-3) */
int bullet_speed_upgrade = 0;  /* Faster bullets (level 0-3) */
int missile_upgrade = 0;       /* More missiles capacity (level 0-2) */

/* Upgrade costs */
#define COST_HEALTH 500        /* +250 per upgrade purchased */
#define COST_AUTO_FIRE 1500
#define COST_SPREAD 5000
#define COST_DAMAGE 10000
#define COST_FIRE_RATE 2000    /* +1000 per level */
#define COST_BULLET_SPEED 1000 /* +500 per level */
#define COST_MISSILE 3000      /* +1500 per level */

/* Cheat system */
int cheat_mode_active = 0;
int cheat_key_count = 0;
clock_t cheat_last_press = 0;

/* Scancode for number keys */
#define SC_0 0x0B
#define SC_4 0x05
#define SC_5 0x06
#define SC_6 0x07
#define SC_7 0x08
#define SC_8 0x09

/* Ship sprite (16x16) - Spaceship facing RIGHT */
/* Sleek fighter design with cockpit, wings, and engine thrusters */
/* Color IDs: 1=main hull, 2=accent, 15=white window, 12=red engines, 14=yellow thrust */
unsigned char ship_sprite[16][16] = {
    {0,0,0,0,0,0,0,0,0,1,1,0,0,0,0,0},      /* Top wing tip */
    {0,0,0,0,0,0,0,0,1,2,2,1,0,0,0,0},
    {0,0,0,0,0,0,0,1,2,2,2,1,1,0,0,0},      /* Top wing */
    {0,0,0,0,0,0,1,2,2,2,1,1,1,1,0,0},
    {0,0,0,0,0,1,2,2,15,15,2,2,1,1,1,0},    /* Cockpit with window */
    {0,0,0,1,1,2,2,15,15,15,2,2,2,1,1,1},   /* Main body */
    {0,12,14,2,2,2,2,2,2,2,2,2,2,2,1,1},    /* Engine + body + nose */
    {12,12,14,14,2,2,2,2,2,2,2,2,2,1,1,1},  /* Thrust flames + nose point */
    {12,12,14,14,2,2,2,2,2,2,2,2,2,1,1,1},  /* Thrust flames + nose point */
    {0,12,14,2,2,2,2,2,2,2,2,2,2,2,1,1},    /* Engine + body */
    {0,0,0,1,1,2,2,15,15,15,2,2,2,1,1,1},   /* Bottom body */
    {0,0,0,0,0,1,2,2,15,15,2,2,1,1,1,0},    /* Bottom cockpit */
    {0,0,0,0,0,0,1,2,2,2,1,1,1,1,0,0},      /* Bottom wing */
    {0,0,0,0,0,0,0,1,2,2,2,1,1,0,0,0},
    {0,0,0,0,0,0,0,0,1,2,2,1,0,0,0,0},      /* Bottom wing tip */
    {0,0,0,0,0,0,0,0,0,1,1,0,0,0,0,0}
};

/* Enemy Type 0: Basic fighter (red) */
unsigned char enemy_sprite_0[12][12] = {
    {0,0,0,0,4,4,4,4,0,0,0,0},
    {0,0,0,4,4,12,12,4,4,0,0,0},
    {0,0,4,4,12,12,12,12,4,4,0,0},
    {0,4,4,12,12,12,12,12,12,4,4,0},
    {4,4,12,12,12,12,12,12,12,12,4,4},
    {4,12,12,12,12,12,12,12,12,12,12,4},
    {4,12,12,12,12,12,12,12,12,12,12,4},
    {4,4,12,12,12,12,12,12,12,12,4,4},
    {0,4,4,12,12,12,12,12,12,4,4,0},
    {0,0,4,4,12,12,12,12,4,4,0,0},
    {0,0,0,4,4,12,12,4,4,0,0,0},
    {0,0,0,0,4,4,4,4,0,0,0,0}
};

/* Enemy Type 1: Shooter (green) */
unsigned char enemy_sprite_1[12][12] = {
    {0,0,2,2,0,0,0,0,2,2,0,0},
    {0,2,2,10,2,0,0,2,10,2,2,0},
    {2,2,10,10,10,2,2,10,10,10,2,2},
    {2,10,10,10,10,10,10,10,10,10,10,2},
    {0,2,10,10,10,10,10,10,10,10,2,0},
    {0,0,2,10,10,10,10,10,10,2,0,0},
    {0,0,2,10,10,10,10,10,10,2,0,0},
    {0,2,10,10,10,10,10,10,10,10,2,0},
    {2,10,10,10,10,10,10,10,10,10,10,2},
    {2,2,10,10,10,2,2,10,10,10,2,2},
    {0,2,2,10,2,0,0,2,10,2,2,0},
    {0,0,2,2,0,0,0,0,2,2,0,0}
};

/* Enemy Type 2: Fast (blue/cyan) */
unsigned char enemy_sprite_2[12][12] = {
    {0,0,0,1,1,1,1,1,1,0,0,0},
    {0,0,1,1,9,9,9,9,1,1,0,0},
    {0,1,1,9,9,11,11,9,9,1,1,0},
    {1,1,9,9,11,11,11,11,9,9,1,1},
    {1,9,9,11,11,3,3,11,11,9,9,1},
    {1,9,11,11,3,3,3,3,11,11,9,1},
    {1,9,11,11,3,3,3,3,11,11,9,1},
    {1,9,9,11,11,3,3,11,11,9,9,1},
    {1,1,9,9,11,11,11,11,9,9,1,1},
    {0,1,1,9,9,11,11,9,9,1,1,0},
    {0,0,1,1,9,9,9,9,1,1,0,0},
    {0,0,0,1,1,1,1,1,1,0,0,0}
};

/* Enemy Type 3: Kamikaze (orange/yellow - fast & aggressive) */
unsigned char enemy_sprite_3[12][12] = {
    {0,0,0,0,0,6,6,0,0,0,0,0},
    {0,0,0,0,6,6,14,6,0,0,0,0},
    {0,0,0,6,6,14,14,6,6,0,0,0},
    {0,0,6,6,14,14,14,14,6,6,0,0},
    {0,6,6,14,14,12,12,14,14,6,6,0},
    {6,6,14,14,12,12,12,12,14,14,6,6},
    {6,6,14,14,12,12,12,12,14,14,6,6},
    {0,6,6,14,14,12,12,14,14,6,6,0},
    {0,0,6,6,14,14,14,14,6,6,0,0},
    {0,0,0,6,6,14,14,6,6,0,0,0},
    {0,0,0,0,6,6,14,6,0,0,0,0},
    {0,0,0,0,0,6,6,0,0,0,0,0}
};

/* Enemy Type 4: Tank (brown/gray - slow, lots of HP) */
unsigned char enemy_sprite_4[12][12] = {
    {0,0,0,6,6,6,6,6,6,0,0,0},
    {0,0,6,6,8,8,8,8,6,6,0,0},
    {0,6,6,8,8,7,7,8,8,6,6,0},
    {6,6,8,8,7,7,7,7,8,8,6,6},
    {6,8,8,7,7,7,7,7,7,8,8,6},
    {6,8,7,7,7,7,7,7,7,7,8,6},
    {6,8,7,7,7,7,7,7,7,7,8,6},
    {6,8,8,7,7,7,7,7,7,8,8,6},
    {6,6,8,8,7,7,7,7,8,8,6,6},
    {0,6,6,8,8,7,7,8,8,6,6,0},
    {0,0,6,6,8,8,8,8,6,6,0,0},
    {0,0,0,6,6,6,6,6,6,0,0,0}
};

/* Boss sprite (32x24) - Large alien mothership */
unsigned char boss_sprite[24][32] = {
    {0,0,0,0,0,0,0,0,0,0,0,0,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,4,4,4,12,12,12,12,12,12,4,4,4,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,4,4,4,12,12,12,4,4,4,4,12,12,12,4,4,4,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,4,4,4,12,12,12,4,4,4,8,8,4,4,4,12,12,12,4,4,4,0,0,0,0,0,0},
    {0,0,0,0,4,4,4,12,12,12,4,4,4,8,8,8,8,8,8,4,4,4,12,12,12,4,4,4,0,0,0,0},
    {0,0,4,4,4,12,12,12,4,4,4,8,8,8,14,14,14,14,8,8,8,4,4,4,12,12,12,4,4,4,0,0},
    {0,4,4,12,12,12,4,4,4,8,8,8,14,14,15,15,15,15,14,14,8,8,8,4,4,4,12,12,12,4,4,0},
    {4,4,12,12,4,4,4,8,8,8,14,14,15,15,15,15,15,15,15,15,14,14,8,8,8,4,4,4,12,12,4,4},
    {4,12,12,4,4,8,8,8,14,14,15,15,15,12,12,12,12,12,12,15,15,15,14,14,8,8,8,4,4,12,12,4},
    {4,12,4,4,8,8,14,14,15,15,15,12,12,4,4,4,4,4,4,12,12,15,15,15,14,14,8,8,4,4,12,4},
    {4,4,4,8,8,14,14,15,15,12,12,4,4,4,0,0,0,0,4,4,4,12,12,15,15,14,14,8,8,4,4,4},
    {4,4,8,8,14,14,15,15,12,12,4,4,0,0,0,0,0,0,0,0,4,4,12,12,15,15,14,14,8,8,4,4},
    {4,4,8,8,14,14,15,15,12,12,4,4,0,0,0,0,0,0,0,0,4,4,12,12,15,15,14,14,8,8,4,4},
    {4,4,4,8,8,14,14,15,15,12,12,4,4,4,0,0,0,0,4,4,4,12,12,15,15,14,14,8,8,4,4,4},
    {4,12,4,4,8,8,14,14,15,15,15,12,12,4,4,4,4,4,4,12,12,15,15,15,14,14,8,8,4,4,12,4},
    {4,12,12,4,4,8,8,8,14,14,15,15,15,12,12,12,12,12,12,15,15,15,14,14,8,8,8,4,4,12,12,4},
    {4,4,12,12,4,4,4,8,8,8,14,14,15,15,15,15,15,15,15,15,14,14,8,8,8,4,4,4,12,12,4,4},
    {0,4,4,12,12,12,4,4,4,8,8,8,14,14,15,15,15,15,14,14,8,8,8,4,4,4,12,12,12,4,4,0},
    {0,0,4,4,4,12,12,12,4,4,4,8,8,8,14,14,14,14,8,8,8,4,4,4,12,12,12,4,4,4,0,0},
    {0,0,0,0,4,4,4,12,12,12,4,4,4,8,8,8,8,8,8,4,4,4,12,12,12,4,4,4,0,0,0,0},
    {0,0,0,0,0,0,4,4,4,12,12,12,4,4,4,8,8,4,4,4,12,12,12,4,4,4,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,4,4,4,12,12,12,4,4,4,4,12,12,12,4,4,4,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,4,4,4,12,12,12,12,12,12,4,4,4,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,0,0,4,4,4,4,4,4,4,4,0,0,0,0,0,0,0,0,0,0,0,0}
};

/* Boss Stage 2 - Green Bio-Organism (32x24) */
unsigned char boss_sprite_2[24][32] = {
    {0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,2,2,2,10,10,10,10,10,10,2,2,2,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,2,2,2,10,10,10,2,2,2,2,10,10,10,2,2,2,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,2,2,2,10,10,10,2,2,2,15,15,2,2,2,10,10,10,2,2,2,0,0,0,0,0,0,0},
    {0,0,0,2,2,2,10,10,10,2,2,2,15,15,15,15,15,15,2,2,2,10,10,10,2,2,2,0,0,0,0,0},
    {0,2,2,2,10,10,10,2,2,2,15,15,15,10,10,10,10,15,15,15,2,2,2,10,10,10,2,2,2,0,0,0},
    {2,2,10,10,10,2,2,2,15,15,15,10,10,2,2,2,2,10,10,15,15,15,2,2,2,10,10,10,2,2,0,0},
    {2,10,10,2,2,2,15,15,15,10,10,2,2,2,0,0,2,2,2,10,10,15,15,15,2,2,2,10,10,2,0,0},
    {2,10,2,2,15,15,15,10,10,2,2,2,0,0,0,0,0,0,2,2,2,10,10,15,15,15,2,2,10,2,0,0},
    {2,2,2,15,15,15,10,10,2,2,2,0,0,0,0,0,0,0,0,2,2,2,10,10,15,15,15,2,2,2,0,0},
    {2,2,15,15,10,10,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,10,10,15,15,2,2,0,0},
    {2,15,15,10,10,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,10,10,15,15,2,0,0,0},
    {2,15,15,10,10,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,10,10,15,15,2,0,0,0},
    {2,2,15,15,10,10,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,10,10,15,15,2,2,0,0},
    {2,2,2,15,15,15,10,10,2,2,2,0,0,0,0,0,0,0,0,2,2,2,10,10,15,15,15,2,2,2,0,0},
    {2,10,2,2,15,15,15,10,10,2,2,2,0,0,0,0,0,0,2,2,2,10,10,15,15,15,2,2,10,2,0,0},
    {2,10,10,2,2,2,15,15,15,10,10,2,2,2,0,0,2,2,2,10,10,15,15,15,2,2,2,10,10,2,0,0},
    {2,2,10,10,10,2,2,2,15,15,15,10,10,2,2,2,2,10,10,15,15,15,2,2,2,10,10,10,2,2,0,0},
    {0,2,2,2,10,10,10,2,2,2,15,15,15,10,10,10,10,15,15,15,2,2,2,10,10,10,2,2,2,0,0,0},
    {0,0,0,2,2,2,10,10,10,2,2,2,15,15,15,15,15,15,2,2,2,10,10,10,2,2,2,0,0,0,0,0},
    {0,0,0,0,0,2,2,2,10,10,10,2,2,2,15,15,2,2,2,10,10,10,2,2,2,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,2,2,2,10,10,10,2,2,2,2,10,10,10,2,2,2,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,2,2,2,10,10,10,10,10,10,2,2,2,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0}
};

/* Boss Stage 3 - Blue Crystal Entity (32x24) */
unsigned char boss_sprite_3[24][32] = {
    {0,0,0,0,0,0,0,0,0,0,1,1,1,9,9,9,9,9,9,1,1,1,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,1,1,1,9,9,9,11,11,11,9,9,9,1,1,1,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,1,1,1,9,9,9,11,11,11,11,11,11,9,9,9,1,1,1,0,0,0,0,0,0,0,0},
    {0,0,0,0,1,1,1,9,9,9,11,11,11,3,3,3,3,11,11,11,9,9,9,1,1,1,0,0,0,0,0,0},
    {0,0,1,1,1,9,9,9,11,11,11,3,3,3,11,11,3,3,3,11,11,11,9,9,9,1,1,1,0,0,0,0},
    {0,1,1,9,9,9,11,11,11,3,3,3,11,11,11,11,11,11,3,3,3,11,11,11,9,9,9,1,1,0,0,0},
    {1,1,9,9,11,11,11,3,3,3,11,11,11,1,1,1,1,11,11,11,3,3,3,11,11,11,9,9,1,1,0,0},
    {1,9,9,11,11,11,3,3,3,11,11,11,1,1,1,1,1,1,11,11,11,3,3,3,11,11,11,9,9,1,0,0},
    {1,9,11,11,11,3,3,3,11,11,11,1,1,1,0,0,1,1,1,11,11,11,3,3,3,11,11,11,9,1,0,0},
    {1,9,11,11,3,3,3,11,11,11,1,1,1,0,0,0,0,1,1,1,11,11,11,3,3,3,11,11,9,1,0,0},
    {1,9,11,11,3,3,11,11,11,1,1,1,0,0,0,0,0,0,1,1,1,11,11,11,3,3,11,11,9,1,0,0},
    {1,9,11,3,3,11,11,11,1,1,1,0,0,0,0,0,0,0,0,1,1,1,11,11,11,3,3,11,9,1,0,0},
    {1,9,11,3,3,11,11,11,1,1,1,0,0,0,0,0,0,0,0,1,1,1,11,11,11,3,3,11,9,1,0,0},
    {1,9,11,11,3,3,11,11,11,1,1,1,0,0,0,0,0,0,1,1,1,11,11,11,3,3,11,11,9,1,0,0},
    {1,9,11,11,3,3,3,11,11,11,1,1,1,0,0,0,0,1,1,1,11,11,11,3,3,3,11,11,9,1,0,0},
    {1,9,11,11,11,3,3,3,11,11,11,1,1,1,0,0,1,1,1,11,11,11,3,3,3,11,11,11,9,1,0,0},
    {1,9,9,11,11,11,3,3,3,11,11,11,1,1,1,1,1,1,11,11,11,3,3,3,11,11,11,9,9,1,0,0},
    {1,1,9,9,11,11,11,3,3,3,11,11,11,1,1,1,1,11,11,11,3,3,3,11,11,11,9,9,1,1,0,0},
    {0,1,1,9,9,9,11,11,11,3,3,3,11,11,11,11,11,11,3,3,3,11,11,11,9,9,9,1,1,0,0,0},
    {0,0,1,1,1,9,9,9,11,11,11,3,3,3,11,11,3,3,3,11,11,11,9,9,9,1,1,1,0,0,0,0},
    {0,0,0,0,1,1,1,9,9,9,11,11,11,3,3,3,3,11,11,11,9,9,9,1,1,1,0,0,0,0,0,0},
    {0,0,0,0,0,0,1,1,1,9,9,9,11,11,11,11,11,11,9,9,9,1,1,1,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,1,1,1,9,9,9,11,11,11,9,9,9,1,1,1,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,1,1,1,9,9,9,9,9,9,1,1,1,0,0,0,0,0,0,0,0,0,0}
};

/* Boss Stage 4 - Yellow/Orange Plasma Core (32x24) */
unsigned char boss_sprite_4[24][32] = {
    {0,0,0,0,0,0,0,0,0,0,0,6,6,6,14,14,14,14,6,6,6,0,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,6,6,6,14,14,14,6,6,14,14,14,6,6,6,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,6,6,6,14,14,14,6,6,6,6,6,14,14,14,6,6,6,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,6,6,6,14,14,14,6,6,6,12,12,6,6,6,14,14,14,6,6,6,0,0,0,0,0,0,0},
    {0,0,0,6,6,6,14,14,14,6,6,6,12,12,12,12,12,12,6,6,6,14,14,14,6,6,6,0,0,0,0,0},
    {0,0,6,6,14,14,14,6,6,6,12,12,12,6,6,6,6,12,12,12,6,6,6,14,14,14,6,6,0,0,0,0},
    {0,6,6,14,14,14,6,6,6,12,12,12,6,6,6,6,6,6,12,12,12,6,6,6,14,14,14,6,6,0,0,0},
    {6,6,14,14,6,6,6,12,12,12,6,6,6,0,0,0,0,6,6,6,12,12,12,6,6,6,14,14,6,6,0,0},
    {6,14,14,6,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,6,14,14,6,0,0},
    {6,14,6,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,6,14,6,0,0},
    {6,14,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,14,6,0,0},
    {6,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,6,0,0},
    {6,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,6,0,0},
    {6,14,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,14,6,0,0},
    {6,14,6,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,6,14,6,0,0},
    {6,14,14,6,6,12,12,12,6,6,6,0,0,0,0,0,0,0,0,6,6,6,12,12,12,6,6,14,14,6,0,0},
    {6,6,14,14,6,6,6,12,12,12,6,6,6,0,0,0,0,6,6,6,12,12,12,6,6,6,14,14,6,6,0,0},
    {0,6,6,14,14,14,6,6,6,12,12,12,6,6,6,6,6,6,12,12,12,6,6,6,14,14,14,6,6,0,0,0},
    {0,0,6,6,14,14,14,6,6,6,12,12,12,6,6,6,6,12,12,12,6,6,6,14,14,14,6,6,0,0,0,0},
    {0,0,0,6,6,6,14,14,14,6,6,6,12,12,12,12,12,12,6,6,6,14,14,14,6,6,6,0,0,0,0,0},
    {0,0,0,0,0,6,6,6,14,14,14,6,6,6,12,12,6,6,6,14,14,14,6,6,6,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,6,6,6,14,14,14,6,6,6,6,6,14,14,14,6,6,6,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,6,6,6,14,14,14,6,6,14,14,14,6,6,6,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,0,6,6,6,14,14,14,14,6,6,6,0,0,0,0,0,0,0,0,0,0,0}
};

/* Boss Stage 5 - Purple Void Cruiser (32x24) */
unsigned char boss_sprite_5[24][32] = {
    {0,0,0,0,0,0,0,0,0,0,5,5,5,13,13,13,13,13,13,5,5,5,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,5,5,5,13,13,13,5,5,5,5,13,13,13,5,5,5,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,5,5,5,13,13,13,5,5,5,1,1,5,5,5,13,13,13,5,5,5,0,0,0,0,0,0},
    {0,0,0,0,5,5,5,13,13,13,5,5,5,1,1,1,1,1,1,5,5,5,13,13,13,5,5,5,0,0,0,0},
    {0,0,5,5,5,13,13,13,5,5,5,1,1,1,5,5,5,5,1,1,1,5,5,5,13,13,13,5,5,5,0,0},
    {0,5,5,13,13,13,5,5,5,1,1,1,5,5,5,15,15,5,5,5,1,1,1,5,5,5,13,13,13,5,5,0},
    {5,5,13,13,13,5,5,5,1,1,1,5,5,5,15,15,15,15,5,5,5,1,1,1,5,5,5,13,13,13,5,5},
    {5,13,13,5,5,5,1,1,1,5,5,5,15,15,15,15,15,15,15,15,5,5,5,1,1,1,5,5,5,13,13,5},
    {5,13,5,5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5,5,13,5},
    {5,5,5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5,5,5},
    {5,5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5,5},
    {5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5},
    {5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5},
    {5,5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5,5},
    {5,5,5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5,5,5},
    {5,13,5,5,1,1,1,5,5,5,15,15,15,0,0,0,0,0,0,15,15,15,5,5,5,1,1,1,5,5,13,5},
    {5,13,13,5,5,5,1,1,1,5,5,5,15,15,15,15,15,15,15,15,5,5,5,1,1,1,5,5,5,13,13,5},
    {5,5,13,13,13,5,5,5,1,1,1,5,5,5,15,15,15,15,5,5,5,1,1,1,5,5,5,13,13,13,5,5},
    {0,5,5,13,13,13,5,5,5,1,1,1,5,5,5,15,15,5,5,5,1,1,1,5,5,5,13,13,13,5,5,0},
    {0,0,5,5,5,13,13,13,5,5,5,1,1,1,5,5,5,5,1,1,1,5,5,5,13,13,13,5,5,5,0,0},
    {0,0,0,0,5,5,5,13,13,13,5,5,5,1,1,1,1,1,1,5,5,5,13,13,13,5,5,5,0,0,0,0},
    {0,0,0,0,0,0,5,5,5,13,13,13,5,5,5,1,1,5,5,5,13,13,13,5,5,5,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,5,5,5,13,13,13,5,5,5,5,13,13,13,5,5,5,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,5,5,5,13,13,13,13,13,13,5,5,5,0,0,0,0,0,0,0,0,0,0}
};

/* Boss Stage 6 - Final Boss: Black/White Destroyer (32x24) */
unsigned char boss_sprite_6[24][32] = {
    {0,0,0,0,0,0,0,0,0,0,8,8,8,15,15,15,15,15,15,8,8,8,0,0,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,8,8,8,15,15,15,8,8,8,8,15,15,15,8,8,8,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,8,8,8,15,15,15,8,8,8,0,0,8,8,8,15,15,15,8,8,8,0,0,0,0,0,0},
    {0,0,0,0,8,8,8,15,15,15,8,8,8,0,0,0,0,0,0,8,8,8,15,15,15,8,8,8,0,0,0,0},
    {0,0,8,8,8,15,15,15,8,8,8,0,0,0,12,12,12,12,0,0,0,8,8,8,15,15,15,8,8,8,0,0},
    {0,8,8,15,15,15,8,8,8,0,0,0,12,12,12,12,12,12,12,12,0,0,0,8,8,8,15,15,15,8,8,0},
    {8,8,15,15,15,8,8,8,0,0,0,12,12,12,12,12,12,12,12,12,12,0,0,0,8,8,8,15,15,15,8,8},
    {8,15,15,8,8,8,0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,8,8,8,15,15,8,0},
    {8,15,8,8,0,0,0,12,12,12,12,12,12,0,0,0,0,12,12,12,12,12,12,0,0,0,8,8,15,8,0,0},
    {8,8,8,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,8,8,8,0,0},
    {8,8,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,8,8,0},
    {8,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,8,0},
    {8,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,8,0},
    {8,8,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,8,8,0},
    {8,8,8,0,0,0,12,12,12,12,12,0,0,0,0,0,0,0,0,12,12,12,12,12,0,0,0,8,8,8,0,0},
    {8,15,8,8,0,0,0,12,12,12,12,12,12,0,0,0,0,12,12,12,12,12,12,0,0,0,8,8,15,8,0,0},
    {8,15,15,8,8,8,0,0,0,12,12,12,12,12,12,12,12,12,12,12,12,12,0,0,0,8,8,8,15,15,8,0},
    {8,8,15,15,15,8,8,8,0,0,0,12,12,12,12,12,12,12,12,12,12,0,0,0,8,8,8,15,15,15,8,8},
    {0,8,8,15,15,15,8,8,8,0,0,0,12,12,12,12,12,12,12,12,0,0,0,8,8,8,15,15,15,8,8,0},
    {0,0,8,8,8,15,15,15,8,8,8,0,0,0,12,12,12,12,0,0,0,8,8,8,15,15,15,8,8,8,0,0},
    {0,0,0,0,8,8,8,15,15,15,8,8,8,0,0,0,0,0,0,8,8,8,15,15,15,8,8,8,0,0,0,0},
    {0,0,0,0,0,0,8,8,8,15,15,15,8,8,8,0,0,8,8,8,15,15,15,8,8,8,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,8,8,8,15,15,15,8,8,8,8,15,15,15,8,8,8,0,0,0,0,0,0,0,0},
    {0,0,0,0,0,0,0,0,0,0,8,8,8,15,15,15,15,15,15,8,8,8,0,0,0,0,0,0,0,0,0,0}
};

/* VGA Functions */
void setMode13h(void) {
    union REGS regs;
    regs.h.ah = 0x00;
    regs.h.al = 0x13;
    int86(0x10, &regs, &regs);
}

void setTextMode(void) {
    union REGS regs;
    regs.h.ah = 0x00;
    regs.h.al = 0x03;
    int86(0x10, &regs, &regs);
}

void setPixel(int x, int y, unsigned char color) {
    if (x >= 0 && x < SCREEN_WIDTH && y >= 0 && y < SCREEN_HEIGHT) {
        buffer[y * SCREEN_WIDTH + x] = color;
    }
}

void clearScreen(unsigned char color) {
    _fmemset(buffer, color, SCREEN_WIDTH * SCREEN_HEIGHT);
}

/* Clear only game area (preserves HUD) */
void clearGameArea(unsigned char color) {
    unsigned char far *ptr = buffer + (SCREEN_WIDTH * 12);  /* Start at line 12 (below HUD) */
    _fmemset(ptr, color, SCREEN_WIDTH * (SCREEN_HEIGHT - 12));
}

/* Clear HUD area (lines 0-11) */
void clearHUD(void) {
    _fmemset(buffer, 0, SCREEN_WIDTH * 12);  /* Black background for HUD */
}

/* Flip buffer to VGA - use fast memory copy */
void flipBuffer(void) {
    _fmemcpy(VGA, buffer, SCREEN_WIDTH * SCREEN_HEIGHT);
}

/* Trigger screen shake with intensity and duration */
void triggerScreenShake(int intensity, int duration) {
    screen_shake_intensity = intensity;
    screen_shake_timer = duration;
}

/* ========== FIREWORKS SYSTEM ========== */

void initFireworks(void) {
    int i;
    for (i = 0; i < 20; i++) {
        fireworks[i].active = 0;
    }
    for (i = 0; i < 200; i++) {
        firework_particles[i].active = 0;
    }
}

void launchFirework(int x, int y, unsigned char color) {
    int i;
    for (i = 0; i < 20; i++) {
        if (!fireworks[i].active) {
            fireworks[i].x = x;
            fireworks[i].y = y;
            fireworks[i].vx = -2 + rand() % 5;  /* Random horizontal drift */
            fireworks[i].vy = -6 - rand() % 4;  /* Upward velocity */
            fireworks[i].life = 40 + rand() % 20;  /* Flight time before explosion */
            fireworks[i].exploded = 0;
            fireworks[i].color = color;
            fireworks[i].active = 1;
            break;
        }
    }
}

void explodeFirework(int x, int y, unsigned char color) {
    int i, j;
    int particles_created = 0;

    /* Create explosion particles in all directions */
    for (i = 0; i < 200 && particles_created < 30; i++) {
        if (!firework_particles[i].active) {
            firework_particles[i].x = x;
            firework_particles[i].y = y;

            /* Random velocity in all directions */
            firework_particles[i].vx = -3 + rand() % 7;
            firework_particles[i].vy = -3 + rand() % 7;
            firework_particles[i].life = 20 + rand() % 15;
            firework_particles[i].color = color + (rand() % 2);  /* Color variation */
            firework_particles[i].active = 1;
            particles_created++;
        }
    }
}

void updateFireworks(void) {
    int i;

    /* Update rockets */
    for (i = 0; i < 20; i++) {
        if (fireworks[i].active) {
            fireworks[i].x += fireworks[i].vx;
            fireworks[i].y += fireworks[i].vy;
            fireworks[i].vy += 1;  /* Gravity */
            fireworks[i].life--;

            /* Check if should explode */
            if (fireworks[i].life <= 0 && !fireworks[i].exploded) {
                explodeFirework(fireworks[i].x, fireworks[i].y, fireworks[i].color);
                fireworks[i].exploded = 1;
                fireworks[i].active = 0;
            }

            /* Deactivate if off screen */
            if (fireworks[i].y < 0 || fireworks[i].y >= SCREEN_HEIGHT ||
                fireworks[i].x < 0 || fireworks[i].x >= SCREEN_WIDTH) {
                fireworks[i].active = 0;
            }
        }
    }

    /* Update explosion particles */
    for (i = 0; i < 200; i++) {
        if (firework_particles[i].active) {
            firework_particles[i].x += firework_particles[i].vx;
            firework_particles[i].y += firework_particles[i].vy;
            firework_particles[i].vy += 1;  /* Gravity */
            firework_particles[i].life--;

            if (firework_particles[i].life <= 0) {
                firework_particles[i].active = 0;
            }
        }
    }
}

void drawFireworks(void) {
    int i;

    /* Draw rockets */
    for (i = 0; i < 20; i++) {
        if (fireworks[i].active && !fireworks[i].exploded) {
            setPixel(fireworks[i].x, fireworks[i].y, fireworks[i].color);
            /* Draw trail */
            if (fireworks[i].y + 1 < SCREEN_HEIGHT) {
                setPixel(fireworks[i].x, fireworks[i].y + 1, fireworks[i].color);
            }
        }
    }

    /* Draw explosion particles */
    for (i = 0; i < 200; i++) {
        if (firework_particles[i].active) {
            setPixel(firework_particles[i].x, firework_particles[i].y, firework_particles[i].color);
        }
    }
}

void drawRect(int x, int y, int w, int h, unsigned char color) {
    int i, j;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            setPixel(x + i + screen_shake_x, y + j + screen_shake_y, color);
        }
    }
}

void drawSprite(int x, int y, unsigned char sprite[][16], int w, int h) {
    int i, j;
    for (j = 0; j < h; j++) {
        for (i = 0; i < w; i++) {
            if (sprite[j][i] != 0) {
                setPixel(x + i + screen_shake_x, y + j + screen_shake_y, sprite[j][i]);
            }
        }
    }
}

/* Draw player ship with health-based colors */
void drawPlayerShip(int x, int y) {
    int i, j;
    unsigned char pixel, color;
    int health_percent;
    unsigned char main_color, accent_color;

    /* Calculate health percentage */
    health_percent = (player.health * 100) / 100;

    /* Color based on health (like Python reference) */
    if (player_invincible) {
        /* Flash white/yellow when invincible */
        int flash = (frame_count / 3) % 2;
        main_color = flash ? 15 : 14;    /* White/Yellow */
        accent_color = flash ? 14 : 15;  /* Yellow/White */
    } else if (health_percent > 70) {
        main_color = 11;   /* Cyan */
        accent_color = 13; /* Magenta */
    } else if (health_percent > 40) {
        main_color = 14;   /* Yellow */
        accent_color = 6;  /* Orange/Brown */
    } else {
        main_color = 12;   /* Red */
        accent_color = 6;  /* Orange/Brown */
    }

    /* Draw sprite with color mapping */
    for (j = 0; j < 16; j++) {
        for (i = 0; i < 16; i++) {
            pixel = ship_sprite[j][i];
            if (pixel == 1) {
                color = main_color;   /* Main color */
            } else if (pixel == 2) {
                color = accent_color; /* Accent color */
            } else if (pixel != 0) {
                color = pixel;        /* Keep original (white window, red engines) */
            } else {
                continue;             /* Transparent */
            }
            setPixel(x + i, y + j, color);
        }
    }
}

void drawEnemySprite(int x, int y, int type) {
    int i, j;
    unsigned char (*sprite)[12];

    /* Select sprite based on enemy type */
    switch(type) {
        case 0: sprite = enemy_sprite_0; break;
        case 1: sprite = enemy_sprite_1; break;
        case 2: sprite = enemy_sprite_2; break;
        case 3: sprite = enemy_sprite_3; break;  /* Kamikaze */
        case 4: sprite = enemy_sprite_4; break;  /* Tank */
        default: sprite = enemy_sprite_0; break;
    }

    for (j = 0; j < 12; j++) {
        for (i = 0; i < 12; i++) {
            if (sprite[j][i] != 0) {
                setPixel(x + i, y + j, sprite[j][i]);
            }
        }
    }
}

/* Initialize game */
void initGame(void) {
    int i;
    long saved_score;

    /* Save score between stages */
    saved_score = player.score;

    player.x = 30;
    player.y = SCREEN_HEIGHT / 2 - 8;
    player.width = 16;
    player.height = 16;
    player.speed = 3;
    player.health = 100;
    player.score = saved_score;  /* Restore score */
    player.shoot_cooldown = 0;

    for (i = 0; i < MAX_BULLETS; i++) {
        bullets[i].active = 0;
    }

    for (i = 0; i < MAX_MISSILES; i++) {
        missiles[i].active = 0;
    }

    for (i = 0; i < MAX_ENEMIES; i++) {
        enemies[i].active = 0;
    }

    for (i = 0; i < MAX_PARTICLES; i++) {
        particles[i].active = 0;
    }

    for (i = 0; i < MAX_POWERUPS; i++) {
        powerups[i].active = 0;
    }

    for (i = 0; i < MAX_FLOATING_TEXT; i++) {
        floating_texts[i].active = 0;
    }

    for (i = 0; i < 100; i++) {
        stars[i].x = rand() % SCREEN_WIDTH;
        stars[i].y = 12 + rand() % (SCREEN_HEIGHT - 12);  /* Start at line 12 (below HUD) */
        stars[i].speed = 1 + rand() % 3;
        stars[i].color = 8 + rand() % 7;
    }

    for (i = 0; i < MAX_TRAIL; i++) {
        trail[i].life = 0;
    }
    trail_index = 0;
    screen_shake_timer = 0;
    powerup_spawn_timer = 0;
    player_invincible = 0;
    invincibility_timer = 0;
    spread_shot_active = 0;
    spread_shot_timer = 0;

    game_over = 0;
    frame_count = 0;
}

void spawnExplosion(int x, int y, unsigned char color) {
    int i, angle;
    int num_particles;
    int speed, c;

    soundExplosion();

    /* Trigger screen shake - stronger for larger explosions */
    screen_shake_timer = 10;
    screen_shake_x = -2 + rand() % 5;
    screen_shake_y = -2 + rand() % 5;

    /* Determine number of particles based on color intensity */
    if (color == 20) {
        num_particles = 40;  /* Big boss explosion */
    } else if (color == 14) {
        num_particles = 20;  /* Medium explosion (missiles) */
    } else {
        num_particles = 12;  /* Small explosion (bullets) */
    }

    for (i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            angle = rand() % 360;
            particles[i].x = x;
            particles[i].y = y;

            /* Varied particle speeds for more dynamic explosions */
            speed = 2 + rand() % 4;
            particles[i].vx = (int)(cos(angle * 3.14159 / 180.0) * speed);
            particles[i].vy = (int)(sin(angle * 3.14159 / 180.0) * speed);

            /* Varied particle lifetimes */
            particles[i].life = 15 + rand() % 25;

            /* Color variation for more interesting explosions */
            if (color == 20) {
                /* Boss explosion - yellow/red/orange mix */
                c = rand() % 3;
                particles[i].color = (c == 0) ? 14 : (c == 1) ? 12 : 6;
            } else if (color == 14) {
                /* Yellow explosion - yellow/white */
                particles[i].color = (rand() % 2) ? 14 : 15;
            } else {
                particles[i].color = color;
            }

            particles[i].active = 1;

            num_particles--;
            if (num_particles <= 0) break;
        }
    }
}

void spawnParticle(int x, int y, int vx, int vy, unsigned char color) {
    int i;
    for (i = 0; i < MAX_PARTICLES; i++) {
        if (!particles[i].active) {
            particles[i].x = x;
            particles[i].y = y;
            particles[i].vx = vx;
            particles[i].vy = vy;
            particles[i].life = 15 + rand() % 15;
            particles[i].color = color;
            particles[i].active = 1;
            break;
        }
    }
}

void spawnFloatingText(int x, int y, int value, unsigned char color) {
    int i;
    for (i = 0; i < MAX_FLOATING_TEXT; i++) {
        if (!floating_texts[i].active) {
            floating_texts[i].x = x;
            floating_texts[i].y = y;
            floating_texts[i].vy = -1;  /* Float upward */
            floating_texts[i].life = 60;  /* 1 second at 60fps */
            floating_texts[i].value = value;
            floating_texts[i].color = color;
            floating_texts[i].active = 1;
            break;
        }
    }
}

void updateFloatingTexts(void) {
    int i;
    for (i = 0; i < MAX_FLOATING_TEXT; i++) {
        if (floating_texts[i].active) {
            floating_texts[i].y += floating_texts[i].vy;
            floating_texts[i].life--;

            if (floating_texts[i].life <= 0) {
                floating_texts[i].active = 0;
            }
        }
    }
}

void drawFloatingTexts(void) {
    int i;
    char text[10];
    unsigned char brightness;

    for (i = 0; i < MAX_FLOATING_TEXT; i++) {
        if (floating_texts[i].active) {
            /* Fade out effect */
            brightness = (floating_texts[i].life * 15) / 60;
            if (brightness > 15) brightness = 15;
            if (brightness < 1) brightness = 1;

            /* Format the value */
            sprintf(text, "+%d", floating_texts[i].value);

            /* Draw text */
            drawTinyText(text, floating_texts[i].x, floating_texts[i].y, brightness);
        }
    }
}

void spawnEnemy(void) {
    int i, type, num_types;

    /* More enemy types in higher stages */
    if (current_stage >= 5) {
        num_types = 7;  /* Include elite and nightmare */
    } else if (current_stage >= 3) {
        num_types = 5;  /* Basic through tank */
    } else {
        num_types = 3;  /* Basic, shooter, fast */
    }

    for (i = 0; i < MAX_ENEMIES; i++) {
        if (!enemies[i].active) {
            type = rand() % num_types;

            enemies[i].x = SCREEN_WIDTH;
            enemies[i].y = 12 + rand() % (SCREEN_HEIGHT - 32);  /* Stay below HUD (line 12+) */
            enemies[i].width = 12;
            enemies[i].height = 12;
            enemies[i].type = type;
            enemies[i].shoot_timer = 0;
            enemies[i].active = 1;
            enemies[i].pattern_timer = 0;

            /* Type-specific stats */
            switch(type) {
                case 0: /* Basic fighter - slow, weak */
                    enemies[i].vx = -2;
                    enemies[i].vy = (rand() % 3) - 1;
                    enemies[i].health = 1;
                    enemies[i].color = 4; /* Red */
                    enemies[i].move_pattern = 0; /* Straight */
                    break;
                case 1: /* Shooter - medium, shoots often */
                    enemies[i].vx = -3;
                    enemies[i].vy = (rand() % 2) - 1;
                    enemies[i].health = 2;
                    enemies[i].color = 2; /* Green */
                    enemies[i].move_pattern = 0; /* Straight */
                    break;
                case 2: /* Fast - fast, weak */
                    enemies[i].vx = -5;
                    enemies[i].vy = (rand() % 4) - 2;
                    enemies[i].health = 1;
                    enemies[i].color = 1; /* Blue */
                    enemies[i].move_pattern = 1; /* Sine wave */
                    break;
                case 3: /* Kamikaze - very fast, aggressive, charges at player */
                    enemies[i].vx = -6;
                    enemies[i].vy = 0;
                    enemies[i].health = 1;
                    enemies[i].color = 6; /* Orange/brown */
                    enemies[i].move_pattern = 0; /* Straight (will target player) */
                    break;
                case 4: /* Tank - slow, very tough */
                    enemies[i].vx = -1;
                    enemies[i].vy = 0;
                    enemies[i].health = 5;  /* High HP! */
                    enemies[i].color = 8; /* Gray */
                    enemies[i].move_pattern = 0; /* Straight */
                    break;
                case 5: /* Elite - tough, fast, sine pattern */
                    enemies[i].vx = -4;
                    enemies[i].vy = 0;
                    enemies[i].health = 3;
                    enemies[i].color = 13; /* Magenta */
                    enemies[i].move_pattern = 1; /* Sine wave */
                    break;
                case 6: /* Nightmare - stage 5+ ultimate enemy */
                    enemies[i].vx = -7;
                    enemies[i].vy = 0;
                    enemies[i].health = 4;
                    enemies[i].color = 14; /* Yellow */
                    enemies[i].move_pattern = 2; /* Zigzag */
                    enemies[i].width = 14;  /* Slightly larger */
                    enemies[i].height = 14;
                    break;
            }
            break;
        }
    }
}

void shootBullet(int x, int y, int vx, int vy, int is_player, unsigned char color) {
    int i;
    for (i = 0; i < MAX_BULLETS; i++) {
        if (!bullets[i].active) {
            bullets[i].x = x;
            bullets[i].y = y;
            bullets[i].vx = vx;
            bullets[i].vy = vy;
            bullets[i].is_player = is_player;
            bullets[i].color = color;
            bullets[i].active = 1;

            /* Sound is played in handleInput for player (once per shot, not per bullet) */
            if (!is_player) {
                soundEnemyShoot();
            }
            break;
        }
    }
}

/* Missile functions - more powerful, slower projectiles */
void shootMissile(int x, int y) {
    int i;
    for (i = 0; i < MAX_MISSILES; i++) {
        if (!missiles[i].active) {
            missiles[i].x = x;
            missiles[i].y = y;
            missiles[i].vx = 3;  /* Slower than bullets */
            missiles[i].vy = 0;
            missiles[i].width = 8;
            missiles[i].height = 4;
            missiles[i].damage = 15;  /* Much more damage than bullets */
            missiles[i].color = 12;   /* Red */
            missiles[i].target_index = -1;  /* No target initially */
            missiles[i].life_time = 0;
            missiles[i].trail_timer = 0;
            missiles[i].active = 1;
            playTone(800, 20);  /* Missile launch sound */
            break;
        }
    }
}

void updateMissiles(void) {
    int i, j;
    int closest_idx, closest_dist, dx, dy, dist;

    for (i = 0; i < MAX_MISSILES; i++) {
        if (missiles[i].active) {
            missiles[i].life_time++;

            /* Missile expires after 5 seconds (300 frames at 60fps) */
            if (missiles[i].life_time > 300) {
                missiles[i].active = 0;
                continue;
            }

            /* Find closest enemy for homing */
            closest_idx = -1;
            closest_dist = 99999;

            /* Check if current target is still valid */
            if (missiles[i].target_index >= 0 &&
                missiles[i].target_index < MAX_ENEMIES &&
                enemies[missiles[i].target_index].active) {
                /* Keep current target */
                closest_idx = missiles[i].target_index;
            } else {
                /* Find new target */
                for (j = 0; j < MAX_ENEMIES; j++) {
                    if (enemies[j].active) {
                        dx = enemies[j].x - missiles[i].x;
                        dy = enemies[j].y - missiles[i].y;
                        dist = dx*dx + dy*dy;  /* Squared distance (faster) */

                        if (dist < closest_dist) {
                            closest_dist = dist;
                            closest_idx = j;
                        }
                    }
                }
                missiles[i].target_index = closest_idx;
            }

            /* Homing behavior towards target */
            if (closest_idx >= 0) {
                dx = enemies[closest_idx].x - missiles[i].x;
                dy = enemies[closest_idx].y - missiles[i].y;

                /* Adjust velocity towards target (simple proportional control) */
                if (dx > 0) missiles[i].vx += 1;
                if (dx < 0 && missiles[i].vx > 2) missiles[i].vx -= 1;
                if (dy > 3) missiles[i].vy += 1;
                if (dy < -3) missiles[i].vy -= 1;

                /* Cap speeds */
                if (missiles[i].vx > 10) missiles[i].vx = 10;
                if (missiles[i].vx < 2) missiles[i].vx = 2;
                if (missiles[i].vy > 4) missiles[i].vy = 4;
                if (missiles[i].vy < -4) missiles[i].vy = -4;
            }

            missiles[i].x += missiles[i].vx;
            missiles[i].y += missiles[i].vy;

            /* Spawn trail particles */
            missiles[i].trail_timer++;
            if (missiles[i].trail_timer > 2) {
                spawnParticle(missiles[i].x - 2, missiles[i].y + 2, -2, 0, 6);
                missiles[i].trail_timer = 0;
            }

            /* Deactivate if off screen */
            if (missiles[i].x > SCREEN_WIDTH || missiles[i].x < 0 ||
                missiles[i].y < 12 || missiles[i].y > SCREEN_HEIGHT) {
                missiles[i].active = 0;
            }
        }
    }
}

void drawMissiles(void) {
    int i, j, k;
    for (i = 0; i < MAX_MISSILES; i++) {
        if (missiles[i].active) {
            /* Draw missile body - rectangular */
            for (j = 0; j < missiles[i].height; j++) {
                for (k = 0; k < missiles[i].width; k++) {
                    /* Missile shape: flame trail effect */
                    if (k < 2) {
                        setPixel(missiles[i].x + k, missiles[i].y + j, 6);  /* Orange trail */
                    } else if (k < 4) {
                        setPixel(missiles[i].x + k, missiles[i].y + j, 14); /* Yellow */
                    } else {
                        setPixel(missiles[i].x + k, missiles[i].y + j, missiles[i].color); /* Red tip */
                    }
                }
            }
        }
    }
}

int checkCollision(int x1, int y1, int w1, int h1, int x2, int y2, int w2, int h2) {
    return (x1 < x2 + w2 && x1 + w1 > x2 && y1 < y2 + h2 && y1 + h1 > y2);
}

void spawnPowerup(int x, int y, int type) {
    int i;
    for (i = 0; i < MAX_POWERUPS; i++) {
        if (!powerups[i].active) {
            powerups[i].x = x;
            powerups[i].y = y;
            powerups[i].type = type;
            powerups[i].active = 1;
            powerups[i].animation_timer = 0;
            break;
        }
    }
}

/* ========== BOSS FUNCTIONS ========== */

void spawnBoss(void) {
    boss.x = SCREEN_WIDTH;  /* Start off-screen right */
    boss.y = SCREEN_HEIGHT / 2 - 12;  /* Center vertically */
    boss.width = 32;
    boss.height = 24;

    /* Scale boss health based on stage */
    boss.max_health = 200 + (current_stage - 1) * 100;  /* +100 HP per stage */
    boss.health = boss.max_health;

    boss.active = 1;
    boss.entering = 1;
    boss.vy = 1;  /* Initial vertical movement */
    boss.shoot_timer = 0;
    boss.movement_timer = 0;

    /* Initialize phase system */
    boss.phase = 1;
    boss.attack_pattern = 0;
    boss.shield_active = 0;
    boss.shield_timer = 0;

    /* Initialize special attack system */
    boss.special_attack_timer = 0;
    boss.special_attack_charging = 0;
    boss.special_attack_charge_time = 0;
}

void updateBoss(void) {
    int i;
    int health_percent;
    int old_phase;

    if (!boss.active) return;

    /* Entry animation - move from right to center-right */
    if (boss.entering) {
        boss.x -= 2;
        if (boss.x <= SCREEN_WIDTH - 60) {
            boss.entering = 0;
        }
        return;
    }

    /* Update boss phase based on health percentage */
    health_percent = (boss.health * 100) / boss.max_health;
    old_phase = boss.phase;

    if (health_percent > 66) {
        boss.phase = 1;  /* Phase 1: Normal attacks */
    } else if (health_percent > 33) {
        boss.phase = 2;  /* Phase 2: Aggressive attacks */
    } else {
        boss.phase = 3;  /* Phase 3: Desperate attacks */
    }

    /* Phase transition effects */
    if (boss.phase != old_phase) {
        /* Spawn particles on phase change */
        for (i = 0; i < 10; i++) {
            spawnParticle(boss.x + boss.width / 2, boss.y + boss.height / 2,
                         (rand() % 10) - 5, (rand() % 10) - 5, 14);
        }
        soundExplosion();  /* Sound effect for phase change */
    }

    /* Shield regeneration in phase 2+ (every 10 seconds) */
    if (boss.phase >= 2) {
        boss.shield_timer++;
        if (boss.shield_timer > 600 && !boss.shield_active) {  /* 600 frames = 10 sec */
            boss.shield_active = 1;
            boss.shield_timer = 0;
        }
        /* Shield depletes after 5 seconds */
        if (boss.shield_active && boss.shield_timer > 300) {
            boss.shield_active = 0;
            boss.shield_timer = 0;
        }
    }

    /* Vertical movement pattern - faster in higher phases */
    boss.movement_timer++;
    if (boss.phase == 3) {
        boss.y += boss.vy * 2;  /* Double speed in phase 3 */
    } else if (boss.phase == 2) {
        boss.y += boss.vy + (boss.vy > 0 ? 1 : -1);  /* 1.5x speed in phase 2 */
    } else {
        boss.y += boss.vy;  /* Normal speed in phase 1 */
    }

    /* Bounce at screen edges (respecting HUD) */
    if (boss.y <= 12) {
        boss.y = 12;
        boss.vy = 1;
    }
    if (boss.y >= SCREEN_HEIGHT - boss.height - 10) {
        boss.y = SCREEN_HEIGHT - boss.height - 10;
        boss.vy = -1;
    }

    /* Boss shooting patterns - vary by phase */
    boss.shoot_timer++;

    if (boss.phase == 1) {
        /* Phase 1: Simple 3-way spread */
        if (boss.shoot_timer > 40) {
            shootBullet(boss.x, boss.y + boss.height / 2, -4, 0, 0, 12);
            shootBullet(boss.x, boss.y + boss.height / 2, -4, -2, 0, 12);
            shootBullet(boss.x, boss.y + boss.height / 2, -4, 2, 0, 12);
            boss.shoot_timer = 0;
        }
    } else if (boss.phase == 2) {
        /* Phase 2: 5-way spread, faster */
        if (boss.shoot_timer > 30) {
            shootBullet(boss.x, boss.y + boss.height / 2, -5, -3, 0, 4);
            shootBullet(boss.x, boss.y + boss.height / 2, -5, -1, 0, 4);
            shootBullet(boss.x, boss.y + boss.height / 2, -5, 0, 0, 4);
            shootBullet(boss.x, boss.y + boss.height / 2, -5, 1, 0, 4);
            shootBullet(boss.x, boss.y + boss.height / 2, -5, 3, 0, 4);
            boss.shoot_timer = 0;
        }
    } else {
        /* Phase 3: Rapid fire + spiral pattern */
        if (boss.shoot_timer > 20) {
            int angle_offset = (boss.movement_timer * 5) % 360;
            /* 6-way spread */
            shootBullet(boss.x, boss.y + boss.height / 2, -6, -4, 0, 14);
            shootBullet(boss.x, boss.y + boss.height / 2, -6, -2, 0, 14);
            shootBullet(boss.x, boss.y + boss.height / 2, -6, 0, 0, 14);
            shootBullet(boss.x, boss.y + boss.height / 2, -6, 2, 0, 14);
            shootBullet(boss.x, boss.y + boss.height / 2, -6, 4, 0, 14);
            /* Extra aimed shot */
            shootBullet(boss.x, boss.y + boss.height / 2, -7, 0, 0, 12);
            boss.shoot_timer = 0;
        }
    }

    /* SPECIAL ATTACK SYSTEM - Telegraphed attacks in phase 2+ */
    if (boss.phase >= 2) {
        boss.special_attack_timer++;

        if (boss.special_attack_charging) {
            /* Charging attack - show warning */
            boss.special_attack_charge_time++;

            if (boss.special_attack_charge_time >= 60) {  /* 1 second charge */
                /* FIRE SPECIAL ATTACK - Laser burst! */
                int j;
                for (j = 0; j < 12; j++) {
                    shootBullet(boss.x, boss.y + boss.height / 2 - 20 + j * 4,
                               -8, 0, 0, 12);  /* Horizontal laser */
                }
                soundExplosion();
                triggerScreenShake(5, 15);
                boss.special_attack_charging = 0;
                boss.special_attack_charge_time = 0;
                boss.special_attack_timer = 0;
            }
        } else {
            /* Trigger special attack every 8 seconds in phase 2, 5 seconds in phase 3 */
            int trigger_time = (boss.phase == 3) ? 300 : 480;
            if (boss.special_attack_timer > trigger_time) {
                boss.special_attack_charging = 1;
                boss.special_attack_charge_time = 0;
                playTone(2000, 15);  /* Warning sound */
            }
        }
    }
}

void drawBoss(void) {
    int i, j, k;
    int draw_x, draw_y;
    unsigned char pixel;
    int shield_pulse;

    if (!boss.active) return;

    /* Draw boss sprite - select sprite based on current stage */
    for (j = 0; j < 24; j++) {
        for (i = 0; i < 32; i++) {
            /* Select appropriate boss sprite for current stage */
            if (current_stage == 1) {
                pixel = boss_sprite[j][i];
            } else if (current_stage == 2) {
                pixel = boss_sprite_2[j][i];
            } else if (current_stage == 3) {
                pixel = boss_sprite_3[j][i];
            } else if (current_stage == 4) {
                pixel = boss_sprite_4[j][i];
            } else if (current_stage == 5) {
                pixel = boss_sprite_5[j][i];
            } else {
                pixel = boss_sprite_6[j][i];  /* Stage 6 - final boss */
            }

            if (pixel != 0) {
                draw_x = boss.x + i;
                draw_y = boss.y + j;

                /* Flash red when charging special attack */
                if (boss.special_attack_charging && (boss.special_attack_charge_time % 10 < 5)) {
                    setPixel(draw_x, draw_y, 12 + (boss.special_attack_charge_time % 3));  /* Red flash */
                } else {
                    setPixel(draw_x, draw_y, pixel);
                }
            }
        }
    }

    /* Draw charging warning effect */
    if (boss.special_attack_charging) {
        /* Draw warning lines emanating from boss */
        int warning_brightness = (boss.special_attack_charge_time * 15) / 60;
        if (warning_brightness > 15) warning_brightness = 15;

        /* Left warning line */
        for (k = 0; k < 30; k++) {
            setPixel(boss.x - k, boss.y + boss.height / 2, warning_brightness);
        }
    }

    /* Draw shield effect if active */
    if (boss.shield_active) {
        /* Pulsing shield effect */
        shield_pulse = (frame_count / 4) % 2;

        /* Draw shield border around boss */
        for (k = 0; k < boss.width + 4; k++) {
            /* Top border */
            if (shield_pulse || (k % 4 == 0)) {
                setPixel(boss.x - 2 + k, boss.y - 2, 11);  /* Cyan shield */
            }
            /* Bottom border */
            if (shield_pulse || (k % 4 == 1)) {
                setPixel(boss.x - 2 + k, boss.y + boss.height + 1, 11);
            }
        }

        for (k = 0; k < boss.height + 4; k++) {
            /* Left border */
            if (shield_pulse || (k % 4 == 2)) {
                setPixel(boss.x - 2, boss.y - 2 + k, 11);
            }
            /* Right border */
            if (shield_pulse || (k % 4 == 3)) {
                setPixel(boss.x + boss.width + 1, boss.y - 2 + k, 11);
            }
        }
    }
}

void drawBossHealthBar(void) {
    int bar_width, bar_x, bar_y, i;
    int health_percentage;
    unsigned char bar_color;

    if (!boss.active) return;

    /* Health bar below HUD area */
    bar_x = 50;
    bar_y = 13;  /* Below HUD line */
    bar_width = 220;

    /* Calculate health percentage */
    health_percentage = (boss.health * bar_width) / boss.max_health;

    /* Color based on health */
    if (health_percentage > bar_width * 2 / 3) {
        bar_color = 10;  /* Green */
    } else if (health_percentage > bar_width / 3) {
        bar_color = 14;  /* Yellow */
    } else {
        bar_color = 12;  /* Red */
    }

    /* Draw boss name */
    drawSmallText("BOSS:", 10, bar_y, 12);

    /* Draw health bar background */
    drawRect(bar_x, bar_y, bar_width, 6, 8);

    /* Draw health bar fill */
    if (health_percentage > 0) {
        drawRect(bar_x, bar_y, health_percentage, 6, bar_color);
    }
}

void updateGame(void) {
    int i, j;

    if (player.shoot_cooldown > 0) {
        player.shoot_cooldown--;
    }

    for (i = 0; i < MAX_BULLETS; i++) {
        if (bullets[i].active) {
            bullets[i].x += bullets[i].vx;
            bullets[i].y += bullets[i].vy;

            if (bullets[i].x < 0 || bullets[i].x > SCREEN_WIDTH ||
                bullets[i].y < 0 || bullets[i].y > SCREEN_HEIGHT) {
                bullets[i].active = 0;
            }
        }
    }

    /* Update missiles */
    updateMissiles();

    for (i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) {
            enemies[i].pattern_timer++;

            /* Type 3 (Kamikaze) - chase player aggressively */
            if (enemies[i].type == 3) {
                /* Move towards player Y position */
                if (enemies[i].y < player.y) {
                    enemies[i].vy = 2;  /* Move down */
                } else if (enemies[i].y > player.y) {
                    enemies[i].vy = -2; /* Move up */
                } else {
                    enemies[i].vy = 0;
                }
            } else {
                /* Apply movement pattern */
                switch(enemies[i].move_pattern) {
                    case 0: /* Straight movement - use existing vy */
                        break;
                    case 1: /* Sine wave pattern */
                        /* Calculate sine wave based on pattern timer */
                        enemies[i].y += (enemies[i].pattern_timer % 40 < 20) ? 1 : -1;
                        break;
                    case 2: /* Zigzag pattern */
                        /* Change direction every 20 frames */
                        if ((enemies[i].pattern_timer % 40) == 0) {
                            enemies[i].vy = -enemies[i].vy;
                            if (enemies[i].vy == 0) enemies[i].vy = 2;
                        }
                        break;
                }
            }

            enemies[i].x += enemies[i].vx;
            if (enemies[i].move_pattern != 1) {  /* Sine wave handles Y separately */
                enemies[i].y += enemies[i].vy;
            }

            /* Keep enemies below HUD (line 12+) */
            if (enemies[i].y < 12) {
                enemies[i].y = 12;
                if (enemies[i].type != 3) {  /* Kamikaze doesn't bounce */
                    enemies[i].vy = -enemies[i].vy;
                }
            }
            if (enemies[i].y > SCREEN_HEIGHT - 20) {
                enemies[i].y = SCREEN_HEIGHT - 20;
                if (enemies[i].type != 3) {  /* Kamikaze doesn't bounce */
                    enemies[i].vy = -enemies[i].vy;
                }
            }

            /* Enemy shooting - different patterns per type */
            enemies[i].shoot_timer++;
            if (enemies[i].type == 1 && enemies[i].shoot_timer > 40) {
                /* Green enemy (shooter) shoots green bullets */
                shootBullet(enemies[i].x, enemies[i].y + 6, -4, 0, 0, 10);
                enemies[i].shoot_timer = 0;
            } else if (enemies[i].type == 0 && enemies[i].shoot_timer > 80) {
                /* Red enemy (basic) shoots occasionally with red bullets */
                shootBullet(enemies[i].x, enemies[i].y + 6, -3, 0, 0, 12);
                enemies[i].shoot_timer = 0;
            } else if (enemies[i].type == 4 && enemies[i].shoot_timer > 100) {
                /* Tank shoots slower but spread pattern */
                shootBullet(enemies[i].x, enemies[i].y + 6, -2, -1, 0, 8);
                shootBullet(enemies[i].x, enemies[i].y + 6, -2, 0, 0, 8);
                shootBullet(enemies[i].x, enemies[i].y + 6, -2, 1, 0, 8);
                enemies[i].shoot_timer = 0;
            } else if (enemies[i].type == 5 && enemies[i].shoot_timer > 50) {
                /* Elite shoots fast with dual bullets */
                shootBullet(enemies[i].x, enemies[i].y + 4, -5, -1, 0, 13);
                shootBullet(enemies[i].x, enemies[i].y + 8, -5, 1, 0, 13);
                enemies[i].shoot_timer = 0;
            } else if (enemies[i].type == 6 && enemies[i].shoot_timer > 30) {
                /* Nightmare shoots very fast with spread */
                shootBullet(enemies[i].x, enemies[i].y + 6, -6, -2, 0, 14);
                shootBullet(enemies[i].x, enemies[i].y + 6, -6, 0, 0, 14);
                shootBullet(enemies[i].x, enemies[i].y + 6, -6, 2, 0, 14);
                enemies[i].shoot_timer = 0;
            }

            if (enemies[i].x < -20) {
                enemies[i].active = 0;
            }
        }
    }

    for (i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            particles[i].x += particles[i].vx;
            particles[i].y += particles[i].vy;
            particles[i].life--;

            if (particles[i].life <= 0) {
                particles[i].active = 0;
            }
        }
    }

    /* Update floating texts */
    updateFloatingTexts();

    /* Update trail */
    for (i = 0; i < MAX_TRAIL; i++) {
        if (trail[i].life > 0) {
            trail[i].life--;
        }
    }

    /* Update screen shake with intensity */
    if (screen_shake_timer > 0) {
        screen_shake_timer--;
        /* Calculate shake based on intensity */
        screen_shake_x = -screen_shake_intensity + rand() % (screen_shake_intensity * 2 + 1);
        screen_shake_y = -screen_shake_intensity + rand() % (screen_shake_intensity * 2 + 1);

        /* Decay intensity over time for smoother effect */
        if (screen_shake_timer % 3 == 0 && screen_shake_intensity > 1) {
            screen_shake_intensity--;
        }
    } else {
        screen_shake_x = 0;
        screen_shake_y = 0;
        screen_shake_intensity = 2;  /* Reset to default */
    }

    for (i = 0; i < 100; i++) {
        stars[i].x -= stars[i].speed;
        if (stars[i].x < 0) {
            stars[i].x = SCREEN_WIDTH;
            stars[i].y = 12 + rand() % (SCREEN_HEIGHT - 12);  /* Keep at line 12+ (below HUD) */
        }
    }

    for (i = 0; i < MAX_BULLETS; i++) {
        if (bullets[i].active && bullets[i].is_player) {
            for (j = 0; j < MAX_ENEMIES; j++) {
                if (enemies[j].active) {
                    if (checkCollision(bullets[i].x, bullets[i].y, 3, 3,
                                      enemies[j].x, enemies[j].y, 12, 12)) {
                        bullets[i].active = 0;
                        enemies[j].health--;

                        if (enemies[j].health <= 0) {
                            spawnExplosion(enemies[j].x + 6, enemies[j].y + 6, 12);
                            enemies[j].active = 0;
                            player.score += 10;
                        }
                    }
                }
            }
        }

        if (bullets[i].active && !bullets[i].is_player) {
            if (checkCollision(bullets[i].x, bullets[i].y, 3, 3,
                              player.x, player.y, 16, 16)) {
                bullets[i].active = 0;
                if (!player_invincible) {
                    player.health -= 10;
                    soundHit();
                    triggerScreenShake(3, 10);  /* Shake on hit */
                    /* Death handled in gameLoop */
                }
            }
        }
    }

    for (i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) {
            if (checkCollision(player.x, player.y, 16, 16,
                              enemies[i].x, enemies[i].y, 12, 12)) {
                int ram_bonus;
                int enemy_value;

                /* Calculate ramming bonus based on enemy type */
                switch(enemies[i].type) {
                    case 0: enemy_value = 50; break;   /* Basic */
                    case 1: enemy_value = 75; break;   /* Shooter */
                    case 2: enemy_value = 100; break;  /* Fast */
                    case 3: enemy_value = 150; break;  /* Kamikaze */
                    case 4: enemy_value = 200; break;  /* Tank */
                    case 5: enemy_value = 250; break;  /* Elite */
                    case 6: enemy_value = 300; break;  /* Nightmare */
                    default: enemy_value = 50; break;
                }

                if (player_invincible) {
                    /* Invincible ramming: full bonus, no damage */
                    ram_bonus = enemy_value * 2;  /* Double points when invincible! */
                    player.score += ram_bonus;
                    enemies[i].active = 0;

                    /* Show floating text */
                    spawnFloatingText(enemies[i].x, enemies[i].y - 10, ram_bonus, 14);

                    /* Big explosion with particles */
                    spawnExplosion(enemies[i].x + 6, enemies[i].y + 6, 14);
                    for (j = 0; j < 5; j++) {
                        spawnParticle(enemies[i].x + 6, enemies[i].y + 6,
                                     (rand() % 8) - 4, (rand() % 8) - 4, 14);
                    }
                    soundExplosion();
                } else {
                    /* Risky ramming: get bonus but take damage */
                    ram_bonus = enemy_value;
                    player.score += ram_bonus;
                    enemies[i].active = 0;

                    /* Show floating text */
                    spawnFloatingText(enemies[i].x, enemies[i].y - 10, ram_bonus, 12);

                    /* Take damage but less than before */
                    player.health -= 15;  /* Reduced from 20 */
                    soundHit();
                    spawnExplosion(enemies[i].x + 6, enemies[i].y + 6, 4);

                    /* Add screen shake */
                    screen_shake_timer = 8;
                }
            }
        }
    }

    /* Missile collisions with enemies */
    for (i = 0; i < MAX_MISSILES; i++) {
        if (missiles[i].active) {
            for (j = 0; j < MAX_ENEMIES; j++) {
                if (enemies[j].active) {
                    if (checkCollision(missiles[i].x, missiles[i].y, missiles[i].width, missiles[i].height,
                                      enemies[j].x, enemies[j].y, 12, 12)) {
                        missiles[i].active = 0;
                        enemies[j].health -= missiles[i].damage;  /* 15 damage! */
                        soundHit();

                        if (enemies[j].health <= 0) {
                            spawnExplosion(enemies[j].x + 6, enemies[j].y + 6, 12);
                            enemies[j].active = 0;
                            player.score += 10;
                        }
                    }
                }
            }
        }
    }

    /* Boss collisions */
    if (boss.active) {
        /* Player bullets hitting boss */
        for (i = 0; i < MAX_BULLETS; i++) {
            if (bullets[i].active && bullets[i].is_player) {
                if (checkCollision(bullets[i].x, bullets[i].y, 3, 3,
                                  boss.x, boss.y, boss.width, boss.height)) {
                    bullets[i].active = 0;

                    /* Shield blocks damage but gets depleted */
                    if (boss.shield_active) {
                        boss.shield_active = 0;  /* Shield destroyed by hit */
                        boss.shield_timer = 0;
                        soundHit();  /* Shield hit sound */
                        spawnParticle(bullets[i].x, bullets[i].y, -2, -2, 11);
                        spawnParticle(bullets[i].x, bullets[i].y, 2, -2, 11);
                        spawnParticle(bullets[i].x, bullets[i].y, -2, 2, 11);
                        spawnParticle(bullets[i].x, bullets[i].y, 2, 2, 11);
                    } else {
                        /* Damage boost: 5 base + 20% if upgrade purchased (6 total) */
                        boss.health -= damage_upgrade ? 6 : 5;

                        /* Boss defeated */
                        if (boss.health <= 0) {
                            boss.active = 0;
                            boss_defeated = 1;
                            player.score += 1000;  /* Big bonus for defeating boss */
                            spawnExplosion(boss.x + boss.width / 2, boss.y + boss.height / 2, 20);
                            soundExplosion();
                            screen_shake_timer = 30;  /* Big screen shake */
                        }
                    }
                }
            }
        }

        /* Missiles hitting boss - MUCH more damage */
        for (i = 0; i < MAX_MISSILES; i++) {
            if (missiles[i].active) {
                if (checkCollision(missiles[i].x, missiles[i].y, missiles[i].width, missiles[i].height,
                                  boss.x, boss.y, boss.width, boss.height)) {
                    missiles[i].active = 0;

                    /* Shield blocks some missile damage but gets destroyed */
                    if (boss.shield_active) {
                        boss.shield_active = 0;
                        boss.shield_timer = 0;
                        boss.health -= missiles[i].damage / 2;  /* Half damage through shield */
                        soundHit();
                        spawnExplosion(missiles[i].x, missiles[i].y, 8);
                    } else {
                        boss.health -= missiles[i].damage;  /* Full 15 damage per missile! */
                        soundHit();
                        spawnExplosion(missiles[i].x, missiles[i].y, 14);
                    }

                    /* Boss defeated */
                    if (boss.health <= 0) {
                        boss.active = 0;
                        boss_defeated = 1;
                        player.score += 1000;  /* Big bonus for defeating boss */
                        spawnExplosion(boss.x + boss.width / 2, boss.y + boss.height / 2, 20);
                        soundExplosion();
                        triggerScreenShake(8, 35);  /* MASSIVE screen shake for boss! */
                    }
                }
            }
        }

        /* Boss ramming player */
        if (!player_invincible) {
            if (checkCollision(player.x, player.y, 16, 16,
                              boss.x, boss.y, boss.width, boss.height)) {
                player.health -= 30;  /* Boss does more damage */
                soundHit();
                /* Death handled in gameLoop */
            }
        }
    }

    /* Stop spawning enemies when boss appears */
    if (!boss.active && !boss_defeated) {
        enemy_spawn_timer++;
        /* Spawn rate increases with stage, spawn multiple enemies */
        if (enemy_spawn_timer > (45 - current_stage * 3)) {
            int spawn_count = 1;
            /* Spawn more enemies in higher stages */
            if (current_stage >= 3) spawn_count = 2;
            if (current_stage >= 5) spawn_count = 3;

            for (i = 0; i < spawn_count; i++) {
                spawnEnemy();
            }
            enemy_spawn_timer = 0;
        }
    }

    /* Update powerups */
    for (i = 0; i < MAX_POWERUPS; i++) {
        if (powerups[i].active) {
            powerups[i].x -= 2;  /* Move left */
            powerups[i].animation_timer++;

            /* Remove if off screen */
            if (powerups[i].x < -16) {
                powerups[i].active = 0;
            }

            /* Check collision with player */
            if (checkCollision(player.x, player.y, 16, 16,
                              powerups[i].x, powerups[i].y, 12, 12)) {
                powerups[i].active = 0;
                playTone(1200, 50);  /* Powerup sound */

                if (powerups[i].type == 0) {
                    /* Health powerup */
                    player.health += 50;
                    if (player.health > 100) player.health = 100;
                } else if (powerups[i].type == 1) {
                    /* Invincibility */
                    player_invincible = 1;
                    invincibility_timer = 300;  /* 10 seconds at 30 FPS */
                } else if (powerups[i].type == 2) {
                    /* Spread shot */
                    spread_shot_active = 1;
                    spread_shot_timer = 600;  /* 20 seconds at 30 FPS */
                }
            }
        }
    }

    /* Update powerup timers */
    if (invincibility_timer > 0) {
        invincibility_timer--;
        if (invincibility_timer == 0) {
            player_invincible = 0;
        }
    }
    if (spread_shot_timer > 0) {
        spread_shot_timer--;
        if (spread_shot_timer == 0) {
            spread_shot_active = 0;
        }
    }

    /* Spawn powerups occasionally (not during boss fight) */
    if (!boss.active) {
        powerup_spawn_timer++;
        if (powerup_spawn_timer > 300) {  /* Every 10 seconds */
            int type = rand() % 3;
            spawnPowerup(SCREEN_WIDTH - 10, 12 + rand() % (SCREEN_HEIGHT - 32), type);  /* Stay below HUD */
            powerup_spawn_timer = 0;
        }
    }

    /* Update boss */
    updateBoss();

    /* Spawn boss after 60 seconds */
    game_elapsed_seconds = (int)((clock() - game_start_time) / CLOCKS_PER_SEC);
    if (game_elapsed_seconds >= boss_spawn_time && !boss.active && !boss_defeated) {
        spawnBoss();
    }

    frame_count++;
}

/* Simple 5x7 bitmap font */
unsigned char font_5x7[95][7] = {
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, /* Space */
    {0x04, 0x04, 0x04, 0x04, 0x00, 0x04, 0x00}, /* ! */
    {0x0A, 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00}, /* " */
    {0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x00, 0x00}, /* # */
    {0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04}, /* $ */
    {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, /* % */
    {0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}, /* & */
    {0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}, /* ' */
    {0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}, /* ( */
    {0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}, /* ) */
    {0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00}, /* * */
    {0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}, /* + */
    {0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}, /* , */
    {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, /* - */
    {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, /* . */
    {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}, /* / */
    {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, /* 0 */
    {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* 1 */
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, /* 2 */
    {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, /* 3 */
    {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, /* 4 */
    {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, /* 5 */
    {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, /* 6 */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, /* 7 */
    {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, /* 8 */
    {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, /* 9 */
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}, /* : */
    {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08}, /* ; */
    {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}, /* < */
    {0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}, /* = */
    {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}, /* > */
    {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}, /* ? */
    {0x0E, 0x11, 0x01, 0x0D, 0x15, 0x15, 0x0E}, /* @ */
    {0x0E, 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11}, /* A */
    {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, /* B */
    {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, /* C */
    {0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}, /* D */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, /* E */
    {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, /* F */
    {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, /* G */
    {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, /* H */
    {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* I */
    {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, /* J */
    {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, /* K */
    {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, /* L */
    {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, /* M */
    {0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, /* N */
    {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* O */
    {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, /* P */
    {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, /* Q */
    {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, /* R */
    {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, /* S */
    {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, /* T */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, /* U */
    {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, /* V */
    {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, /* W */
    {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, /* X */
    {0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, /* Y */
    {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, /* Z */
};

/* Draw character using bitmap font (scaled 2x) */
void drawChar(char c, int x, int y, unsigned char color) {
    int row, col, bit;
    unsigned char *glyph;

    if (c == ' ') return;
    if (c < 32 || c > 90) c = '?';

    glyph = font_5x7[c - 32];

    for (row = 0; row < 7; row++) {
        for (col = 0; col < 5; col++) {
            bit = (glyph[row] >> (4 - col)) & 1;
            if (bit) {
                /* Draw 2x2 pixels for each bit */
                setPixel(x + col * 2, y + row * 2, color);
                setPixel(x + col * 2 + 1, y + row * 2, color);
                setPixel(x + col * 2, y + row * 2 + 1, color);
                setPixel(x + col * 2 + 1, y + row * 2 + 1, color);
            }
        }
    }
}

/* Draw small single character (5x7 pixels, 1:1 scale) */
void drawSmallChar(char c, int x, int y, unsigned char color) {
    int row, col, bit;
    unsigned char *glyph;

    if (c == ' ') return;
    if (c < 32 || c > 126) c = '?';

    glyph = font_5x7[c - 32];

    for (row = 0; row < 7; row++) {
        for (col = 0; col < 5; col++) {
            bit = (glyph[row] >> (4 - col)) & 1;
            if (bit) {
                setPixel(x + col, y + row, color);
            }
        }
    }
}

/* Draw small text string */
void drawSmallText(char *text, int x, int y, unsigned char color) {
    int i;
    int len = strlen(text);

    for (i = 0; i < len; i++) {
        drawSmallChar(text[i], x, y, color);
        x += 6; /* 5 pixels + 1 spacing */
    }
}

/* Draw small text centered on screen */
void drawSmallTextCentered(char *text, int y, unsigned char color) {
    int len = strlen(text);
    int total_width = len * 6;  /* Each char is 5 pixels + 1 spacing = 6 total */
    int x = (SCREEN_WIDTH - total_width) / 2;
    drawSmallText(text, x, y, color);
}

/* Draw tiny text (6 pixels spacing for better readability) */
void drawTinyText(char *text, int x, int y, unsigned char color) {
    int i;
    int len = strlen(text);

    for (i = 0; i < len; i++) {
        drawSmallChar(text[i], x, y, color);
        x += 6; /* 6 pixels - better spacing */
    }
}

/* Draw large text centered on screen */
void drawBigText(char *text, int y, unsigned char color) {
    int len = strlen(text);
    int total_width;
    int x;
    int i;

    /* Calculate total width: each char is 10 pixels (5*2), spacing is 2 pixels */
    /* Total width = (num_chars * 10) + ((num_chars - 1) * 2) */
    total_width = (len * 10) + ((len - 1) * 2);
    x = (SCREEN_WIDTH - total_width) / 2;

    for (i = 0; i < len; i++) {
        drawChar(text[i], x, y, color);
        x += 12;  /* 10 pixels char + 2 spacing */
    }
}

/* Intro sequence: JUSTGAMES.ES */
void showIntroJustgames(void) {
    int i, frame;
    unsigned char brightness;

    for (frame = 0; frame < 90; frame++) {
        clearScreen(0);

        /* Animated stars */
        for (i = 0; i < 100; i++) {
            setPixel(stars[i].x, stars[i].y, stars[i].color);
            stars[i].x -= stars[i].speed;
            if (stars[i].x < 0) {
                stars[i].x = SCREEN_WIDTH;
            }
        }

        /* Fade in/out text */
        if (frame < 30) {
            brightness = (frame * 255) / 30;
        } else if (frame > 60) {
            brightness = ((90 - frame) * 255) / 30;
        } else {
            brightness = 255;
        }

        brightness = (brightness * 15) / 255;
        drawBigText("JUSTGAMES.ES", SCREEN_HEIGHT / 2 - 4, brightness);

        updateMusic(); /* Update background music */

        flipBuffer(); /* Copy buffer to screen */
        delay(33); /* ~30 FPS */

        /* Allow ESC or SPACE to skip */
        if (keys[SC_ESC] || keys[SC_SPACE]) break;
    }
}

/* Intro sequence: Game title */
void showIntroTitle(void) {
    int i, frame;
    unsigned char brightness;

    for (frame = 0; frame < 90; frame++) {
        clearScreen(0);

        /* Animated stars */
        for (i = 0; i < 100; i++) {
            setPixel(stars[i].x, stars[i].y, stars[i].color + 4);
            stars[i].x -= stars[i].speed;
            if (stars[i].x < 0) {
                stars[i].x = SCREEN_WIDTH;
            }
        }

        /* Fade in/out */
        if (frame < 30) {
            brightness = (frame * 255) / 30;
        } else if (frame > 60) {
            brightness = ((90 - frame) * 255) / 30;
        } else {
            brightness = 255;
        }

        brightness = (brightness * 14) / 255;
        drawBigText("COSMIC RUSH 2", SCREEN_HEIGHT / 2 - 10, brightness);
        drawBigText("8086 EDITION", SCREEN_HEIGHT / 2 + 10, brightness);

        updateMusic(); /* Update background music */

        flipBuffer(); /* Copy buffer to screen */
        delay(33);

        if (keys[SC_ESC] || keys[SC_SPACE]) break;
    }
}

/* Intro sequence: Stage announcement */
void showStageAnnouncement(void) {
    int i, frame;
    unsigned char brightness;
    char stageText[25];
    char themeText[30];
    unsigned char stage_color;

    sprintf(stageText, "STAGE %d", current_stage);

    /* Stage themes */
    switch(current_stage) {
        case 1: sprintf(themeText, "DEEP SPACE"); stage_color = 15; break;
        case 2: sprintf(themeText, "BLUE NEBULA"); stage_color = 9; break;
        case 3: sprintf(themeText, "PURPLE VOID"); stage_color = 13; break;
        case 4: sprintf(themeText, "DANGER ZONE"); stage_color = 12; break;
        case 5: sprintf(themeText, "COSMIC STORM"); stage_color = 14; break;
        case 6: sprintf(themeText, "THE VOID"); stage_color = 11; break;
        default: sprintf(themeText, "UNKNOWN"); stage_color = 8; break;
    }

    for (frame = 0; frame < 90; frame++) {
        clearScreen(0);

        /* Animated stars with stage-specific colors */
        for (i = 0; i < 100; i++) {
            unsigned char star_col;

            switch(current_stage) {
                case 1: star_col = stars[i].color; break;
                case 2: star_col = 1 + (i % 3); break;  /* Blue */
                case 3: star_col = (i % 2) ? 5 : 13; break;  /* Purple */
                case 4: star_col = (i % 2) ? 4 : 12; break;  /* Red */
                case 5: star_col = (i % 2) ? 14 : 6; break;  /* Yellow/orange */
                case 6: star_col = (i % 3 == 0) ? 11 : 8; break;  /* Cyan/gray */
                default: star_col = stars[i].color; break;
            }

            setPixel(stars[i].x, stars[i].y, star_col);
            stars[i].x -= stars[i].speed * 2;
            if (stars[i].x < 0) {
                stars[i].x = SCREEN_WIDTH;
            }
        }

        /* Fade in/out */
        if (frame < 30) {
            brightness = (frame * 255) / 30;
        } else if (frame > 60) {
            brightness = ((90 - frame) * 255) / 30;
        } else {
            brightness = 255;
        }

        brightness = (brightness * 11) / 255;
        drawBigText(stageText, SCREEN_HEIGHT / 2 - 15, brightness);

        /* Draw theme text with stage color - centered */
        if (brightness > 0) {
            unsigned char theme_brightness = (brightness * stage_color) / 15;
            int text_len = 0;
            int text_x;

            if (theme_brightness > 15) theme_brightness = 15;
            if (theme_brightness < 1) theme_brightness = 1;

            /* Calculate text length for centering */
            while (themeText[text_len] != '\0') text_len++;

            /* Small text is 4 pixels wide per character + 1 pixel spacing */
            text_x = (SCREEN_WIDTH - (text_len * 5)) / 2;

            drawSmallText(themeText, text_x, SCREEN_HEIGHT / 2 + 10, theme_brightness);
        }

        updateMusic(); /* Update background music */

        flipBuffer(); /* Copy buffer to screen */
        delay(33);

        if (keys[SC_ESC] || keys[SC_SPACE]) break;
    }
}

void renderGame(void) {
    int i, minutes, seconds;
    char scoreText[30];
    char timerText[20];

    /* Calculate elapsed time */
    game_elapsed_seconds = (int)((clock() - game_start_time) / CLOCKS_PER_SEC);

    /* Show countdown until boss appears, then normal time */
    if (!boss.active && !boss_defeated) {
        int time_until_boss = boss_spawn_time - game_elapsed_seconds;
        if (time_until_boss < 0) time_until_boss = 0;
        minutes = time_until_boss / 60;
        seconds = time_until_boss % 60;
    } else {
        minutes = game_elapsed_seconds / 60;
        seconds = game_elapsed_seconds % 60;
    }

    /* Clear HUD area with black background every frame */
    clearHUD();

    /* Clear game area with stage-specific background color */
    switch(current_stage) {
        case 1: clearGameArea(0); break;  /* Stage 1: Black space */
        case 2: clearGameArea(0); break;  /* Stage 2: Dark blue tint */
        case 3: clearGameArea(0); break;  /* Stage 3: Purple nebula */
        case 4: clearGameArea(0); break;  /* Stage 4: Red zone */
        case 5: clearGameArea(0); break;  /* Stage 5: Deep space */
        case 6: clearGameArea(0); break;  /* Stage 6: Cosmic void */
        default: clearGameArea(0); break;
    }

    /* Draw stage-specific background effects */
    /* Stage 2: Nebula clouds */
    if (current_stage == 2) {
        for (i = 0; i < 20; i++) {
            int nx = (i * 50 + frame_count) % SCREEN_WIDTH;
            int ny = 12 + (i * 37) % (SCREEN_HEIGHT - 24);
            setPixel(nx, ny, 1);  /* Blue nebula dots */
            setPixel(nx + 1, ny, 1);
        }
    }

    /* Stage 3: Purple nebula effect */
    if (current_stage == 3) {
        for (i = 0; i < 25; i++) {
            int nx = (i * 40 + frame_count / 2) % SCREEN_WIDTH;
            int ny = 12 + (i * 29) % (SCREEN_HEIGHT - 24);
            setPixel(nx, ny, 5);  /* Purple/magenta dots */
            if (i % 3 == 0) setPixel(nx + 1, ny + 1, 13);  /* Light magenta */
        }
    }

    /* Stage 4: Red danger zone effects */
    if (current_stage == 4) {
        for (i = 0; i < 15; i++) {
            int nx = (i * 60 - frame_count) % SCREEN_WIDTH;
            int ny = 12 + (i * 43) % (SCREEN_HEIGHT - 24);
            setPixel(nx, ny, 4);  /* Red warning dots */
            if (i % 2 == 0) setPixel(nx + 2, ny, 12);  /* Bright red */
        }
    }

    /* Stage 5: Cosmic storm */
    if (current_stage == 5) {
        for (i = 0; i < 30; i++) {
            int nx = (i * 35 + frame_count * 2) % SCREEN_WIDTH;
            int ny = 12 + (i * 19) % (SCREEN_HEIGHT - 24);
            setPixel(nx, ny, 14);  /* Yellow energy */
            if (i % 4 == 0) setPixel(nx - 1, ny + 1, 6);  /* Orange */
        }
    }

    /* Stage 6: Void rifts */
    if (current_stage == 6) {
        for (i = 0; i < 20; i++) {
            int nx = (i * 45 - frame_count / 2) % SCREEN_WIDTH;
            int ny = 12 + (i * 31) % (SCREEN_HEIGHT - 24);
            setPixel(nx, ny, 8);  /* Dark gray rifts */
            setPixel(nx + 1, ny, 15);  /* White energy */
            if (i % 3 == 0) setPixel(nx, ny + 1, 11);  /* Cyan */
        }
    }

    /* Draw stars with stage-specific colors */
    for (i = 0; i < 100; i++) {
        if (stars[i].y >= 12) {  /* Only draw at line 12+ (below HUD) */
            unsigned char star_color;

            /* Different star colors per stage */
            switch(current_stage) {
                case 1: /* Stage 1: White/gray stars (classic space) */
                    star_color = stars[i].color;
                    break;
                case 2: /* Stage 2: Blue tinted stars */
                    star_color = 1 + (stars[i].color % 3);  /* Blue shades */
                    break;
                case 3: /* Stage 3: Purple/magenta stars */
                    star_color = (stars[i].color % 2) ? 5 : 13;  /* Purple/magenta */
                    break;
                case 4: /* Stage 4: Red/orange stars */
                    star_color = (stars[i].color % 2) ? 4 : 12;  /* Red shades */
                    break;
                case 5: /* Stage 5: Yellow/white stars (energy storm) */
                    star_color = (stars[i].color % 2) ? 14 : 15;  /* Yellow/white */
                    break;
                case 6: /* Stage 6: Cyan/white stars (cosmic void) */
                    star_color = (stars[i].color % 3 == 0) ? 11 : ((stars[i].color % 3 == 1) ? 15 : 8);
                    break;
                default:
                    star_color = stars[i].color;
                    break;
            }

            setPixel(stars[i].x, stars[i].y, star_color);
        }
    }

    /* Draw trail */
    for (i = 0; i < MAX_TRAIL; i++) {
        if (trail[i].life > 0) {
            int alpha = (trail[i].life * 11) / MAX_TRAIL;
            if (alpha > 0 && alpha < 12) {
                setPixel(trail[i].x + screen_shake_x, trail[i].y + screen_shake_y, 8 + alpha);
            }
        }
    }

    for (i = 0; i < MAX_PARTICLES; i++) {
        if (particles[i].active) {
            setPixel(particles[i].x + screen_shake_x, particles[i].y + screen_shake_y, particles[i].color);
        }
    }

    /* Draw floating texts (score popups) */
    drawFloatingTexts();

    /* Draw player with flashing effect when invincible */
    if (!player_invincible || (frame_count / 4) % 2 == 0) {
        drawPlayerShip(player.x + screen_shake_x, player.y + screen_shake_y);
    }

    for (i = 0; i < MAX_ENEMIES; i++) {
        if (enemies[i].active) {
            drawEnemySprite(enemies[i].x + screen_shake_x, enemies[i].y + screen_shake_y, enemies[i].type);
        }
    }

    /* Draw boss */
    if (boss.active) {
        drawBoss();
    }

    for (i = 0; i < MAX_BULLETS; i++) {
        if (bullets[i].active) {
            drawRect(bullets[i].x + screen_shake_x, bullets[i].y + screen_shake_y, 4, 2, bullets[i].color);
        }
    }

    /* Draw missiles */
    drawMissiles();

    /* Draw powerups with pulsing animation */
    for (i = 0; i < MAX_POWERUPS; i++) {
        if (powerups[i].active) {
            int pulse = (powerups[i].animation_timer / 4) % 2;
            unsigned char color;
            char letter;

            if (powerups[i].type == 0) {
                color = 10;  /* Green for health */
                letter = 'H';
            } else if (powerups[i].type == 1) {
                color = 11;  /* Cyan for invincibility */
                letter = 'I';
            } else {
                color = 14;  /* Yellow for spread */
                letter = 'S';
            }

            /* Draw glowing box */
            drawRect(powerups[i].x + screen_shake_x - pulse,
                    powerups[i].y + screen_shake_y - pulse,
                    12 + pulse * 2, 12 + pulse * 2, color);
            /* Draw letter in center (5x7 at 1:1 scale) */
            drawSmallChar(letter,
                         powerups[i].x + screen_shake_x + 3,
                         powerups[i].y + screen_shake_y + 3,
                         15);
        }
    }

    /* Draw HUD every frame (with black background from clearHUD) */
    /* Draw score (left side) */
    sprintf(scoreText, "SCORE:%ld", player.score);
    drawSmallText(scoreText, 2, 2, 15);

    /* Draw HP (center-left) */
    sprintf(scoreText, "HP:%d", player.health);
    drawSmallText(scoreText, 90, 2, player.health > 50 ? 10 : (player.health > 25 ? 14 : 12));

    /* Draw timer (center-right) - countdown before boss, normal after */
    if (!boss.active && !boss_defeated) {
        sprintf(timerText, "BOSS:%d:%02d", minutes, seconds);
        drawSmallText(timerText, 150, 2, 14);  /* Yellow for countdown */
    } else {
        sprintf(timerText, "TIME:%d:%02d", minutes, seconds);
        drawSmallText(timerText, 150, 2, 11);  /* Cyan for normal time */
    }

    /* Draw continues (right side) */
    sprintf(scoreText, "CONT:%d", continues_remaining);
    drawSmallText(scoreText, 250, 2, 15);

    /* Show powerup indicators */
    if (player_invincible) {
        drawSmallText("INV", 295, 2, 11);  /* Invincibility indicator */
    }

    if (spread_shot_active) {
        drawSmallText("SPR", 285, 2, 14);  /* Spread shot indicator */
    }

    /* Show cheat mode indicator on second line */
    if (cheat_mode_active) {
        /* Pulsing yellow/gold color */
        unsigned char cheat_color = (frame_count / 8) % 2 ? 14 : 6;
        drawSmallText("CHEAT MODE", 2, 9, cheat_color);  /* Line 9, below HUD */
    }

    /* Draw boss health bar if boss is active */
    if (boss.active) {
        drawBossHealthBar();
    }

    /* Flip buffer to screen - eliminates flickering */
    flipBuffer();
}

/* Handle input - TRULY SMOOTH with interrupt-driven keyboard */
void handleInput(void) {
    int vx = 0, vy = 0;
    int i;
    clock_t current_time;

    /* Check key states directly - these are updated by interrupt */
    if (keys[SC_UP] || keys[SC_W]) vy = -player.speed;
    if (keys[SC_DOWN] || keys[SC_S]) vy = player.speed;
    if (keys[SC_LEFT] || keys[SC_A]) vx = -player.speed;
    if (keys[SC_RIGHT] || keys[SC_D]) vx = player.speed;

    /* Diagonal normalization */
    if (vx != 0 && vy != 0) {
        vx = (vx * 7) / 10;
        vy = (vy * 7) / 10;
    }

    /* Update position */
    player.x += vx;
    player.y += vy;

    /* Add trail point if moving */
    if (vx != 0 || vy != 0) {
        trail[trail_index].x = player.x + player.width / 2;
        trail[trail_index].y = player.y + player.height / 2;
        trail[trail_index].life = MAX_TRAIL;
        trail_index = (trail_index + 1) % MAX_TRAIL;

        /* Engine particles when moving */
        if (frame_count % 2 == 0) {
            int i;
            for (i = 0; i < MAX_PARTICLES; i++) {
                if (!particles[i].active) {
                    particles[i].x = player.x - 2;
                    particles[i].y = player.y + player.height / 2 + (rand() % 6 - 3);
                    particles[i].vx = -2 - rand() % 2;
                    particles[i].vy = rand() % 3 - 1;
                    particles[i].life = 8 + rand() % 8;
                    particles[i].color = 12 + rand() % 3; /* Yellow/orange */
                    particles[i].active = 1;
                    break;
                }
            }
        }
    }

    /* Clamp to bounds */
    if (player.x < 5) player.x = 5;
    if (player.x > SCREEN_WIDTH - player.width - 5)
        player.x = SCREEN_WIDTH - player.width - 5;
    if (player.y < 12) player.y = 12;  /* Stay below HUD (line 12+) */
    if (player.y > SCREEN_HEIGHT - player.height - 10)
        player.y = SCREEN_HEIGHT - player.height - 10;

    /* Shooting - auto fire if upgrade purchased, or manual */
    if ((auto_fire_upgrade || keys[SC_SPACE]) && player.shoot_cooldown == 0) {
        int bullet_vx;
        int cooldown;

        /* Play shoot sound once per shot (not per bullet) */
        soundShoot();

        /* Bullet speed increases with upgrade */
        bullet_vx = 6 + bullet_speed_upgrade;  /* 6, 7, 8, or 9 */

        /* Spread shot: active from powerup OR permanent upgrade */
        if (spread_shot_active || spread_shot_upgrade) {
            /* Spread shot: 5 bullets in fan pattern */
            shootBullet(player.x + 16, player.y + 7, bullet_vx, 0, 1, 14);   /* Center */
            shootBullet(player.x + 16, player.y + 5, bullet_vx, -2, 1, 14);  /* Up */
            shootBullet(player.x + 16, player.y + 9, bullet_vx, 2, 1, 14);   /* Down */
            shootBullet(player.x + 16, player.y + 3, bullet_vx - 1, -3, 1, 14);  /* Up more */
            shootBullet(player.x + 16, player.y + 11, bullet_vx - 1, 3, 1, 14);  /* Down more */
            cooldown = 12;
        } else {
            /* Normal dual shot */
            shootBullet(player.x + 16, player.y + 5, bullet_vx, 0, 1, 14);
            shootBullet(player.x + 16, player.y + 10, bullet_vx, 0, 1, 14);
            cooldown = 8;
        }

        /* Fire rate upgrade reduces cooldown */
        cooldown -= fire_rate_upgrade * 2;  /* -2 frames per level */
        if (cooldown < 3) cooldown = 3;  /* Min cooldown */
        player.shoot_cooldown = cooldown;
    }

    /* Missile firing - Q key for powerful slow missiles */
    if (keys[SC_Q]) {
        int missiles_to_shoot = 1 + missile_upgrade;  /* 1, 2, or 3 missiles */
        int offset_y;

        keys[SC_Q] = 0;  /* Clear to prevent spam */

        if (missiles_to_shoot == 1) {
            shootMissile(player.x + player.width, player.y + player.height / 2 - 2);
        } else if (missiles_to_shoot == 2) {
            /* Dual missiles */
            shootMissile(player.x + player.width, player.y + 3);
            shootMissile(player.x + player.width, player.y + player.height - 7);
        } else {
            /* Triple missiles */
            shootMissile(player.x + player.width, player.y + player.height / 2 - 2);
            shootMissile(player.x + player.width, player.y + 2);
            shootMissile(player.x + player.width, player.y + player.height - 6);
        }
    }

    /* Cheat code detection */
    /* Press 5 three times to toggle cheat mode */
    if (keys[SC_5]) {
        keys[SC_5] = 0;  /* Clear to avoid repeat */

        current_time = clock();
        /* Reset counter if too much time passed (2 seconds) */
        if ((current_time - cheat_last_press) > CLOCKS_PER_SEC * 2) {
            cheat_key_count = 0;
        }

        cheat_key_count++;
        cheat_last_press = current_time;

        /* Toggle cheat mode after 3 presses */
        if (cheat_key_count >= 3) {
            cheat_mode_active = !cheat_mode_active;
            cheat_key_count = 0;
            playTone(cheat_mode_active ? 1500 : 800, 50);
        }
    }

    /* Cheat codes (only work when cheat mode is active) */
    if (cheat_mode_active) {
        /* Cheat 0: Spawn boss instantly */
        if (keys[SC_0]) {
            keys[SC_0] = 0;
            if (!boss.active && !boss_defeated) {
                spawnBoss();
                playTone(1000, 20);
            }
        }

        /* Cheat 4: Complete stage (defeat boss instantly) */
        if (keys[SC_4]) {
            keys[SC_4] = 0;
            if (boss.active) {
                boss.health = 0;
                boss.active = 0;
                boss_defeated = 1;
                player.score += 1000;
                spawnExplosion(boss.x + boss.width / 2, boss.y + boss.height / 2, 20);
                soundExplosion();
                screen_shake_timer = 30;
                playTone(1500, 50);
            } else if (!boss_defeated) {
                /* Boss not spawned yet, spawn it and defeat it */
                spawnBoss();
                boss.health = 0;
                boss.active = 0;
                boss_defeated = 1;
                player.score += 1000;
                playTone(1500, 50);
            }
        }

        /* Cheat 6: +10000 points */
        if (keys[SC_6]) {
            keys[SC_6] = 0;
            player.score += 10000;
            playTone(1200, 30);
        }

        /* Cheat 7: +1 health upgrade */
        if (keys[SC_7]) {
            keys[SC_7] = 0;
            max_health_upgrades++;
            player.health = 100 + (max_health_upgrades * 25);
            playTone(1300, 30);
        }

        /* Cheat 8: Unlock all upgrades */
        if (keys[SC_8]) {
            keys[SC_8] = 0;
            auto_fire_upgrade = 1;
            spread_shot_upgrade = 1;
            spread_shot_active = 1;
            damage_upgrade = 1;
            playTone(1400, 30);
        }
    }

    /* Quit - only ESC */
    if (keys[SC_ESC]) {
        game_over = 1;
        quit_to_menu = 1;  /* Signal to exit all stages */
    }
}

/* Show continue screen with countdown */
int showContinueScreen(void) {
    int countdown = 10;
    clock_t start_time, current_time;
    int elapsed_sec, last_sec = -1;
    char countText[40];
    char continuesText[40];
    int i;

    clearScreen(0);
    start_time = clock();

    while (countdown > 0) {
        current_time = clock();
        elapsed_sec = (int)((current_time - start_time) / CLOCKS_PER_SEC);
        countdown = 10 - elapsed_sec;

        if (elapsed_sec != last_sec) {
            clearScreen(0);

            /* Draw red stars background */
            for (i = 0; i < 100; i++) {
                setPixel(stars[i].x, stars[i].y, 4 + (stars[i].color % 4));
            }

            /* Title */
            drawBigText("CONTINUE?", 60, 12);

            /* Countdown */
            sprintf(countText, "%d", countdown);
            drawBigText(countText, 90, 14);

            /* Continues remaining */
            sprintf(continuesText, "CONTINUES: %d", continues_remaining);
            drawBigText(continuesText, 120, 10);

            /* Instructions - blinking */
            if (elapsed_sec % 2 == 0) {
                drawBigText("SPACE TO CONTINUE", 150, 15);
                drawBigText("ESC FOR GAME OVER", 165, 8);
            }

            last_sec = elapsed_sec;
        }

        flipBuffer(); /* Copy buffer to screen */

        /* Check for input */
        if (keys[SC_SPACE]) {
            keys[SC_SPACE] = 0;
            continues_remaining--;
            return 1; /* Continue */
        }

        if (keys[SC_ESC]) {
            keys[SC_ESC] = 0;
            return 0; /* Game Over */
        }

        delay(100);
    }

    return 0; /* Timeout - Game Over */
}

/* Show Upgrade Shop between stages */
void showUpgradeShop(void) {
    int i;
    char scoreText[40];
    char stageText[40];
    char option[60];
    int cost, can_afford;
    clock_t start_time = clock();

    /* Switch to Gymnopédie No. 3 by Erik Satie for the shop! */
    setMusicTrack(shopMusic, sizeof(shopMusic) / sizeof(Note));
    if (!musicPlaying) {
        startMusic();
    }

    clearScreen(0);
    keys[SC_ESC] = 0;
    keys[SC_UP] = 0;
    keys[SC_DOWN] = 0;
    keys[SC_SPACE] = 0;
    keys[SC_ENTER] = 0;

    while (1) {
        clearScreen(0);

        /* Draw static color-changing stars background */
        for (i = 0; i < 100; i++) {
            /* Static positions, color cycles through blue shades */
            unsigned char star_color = 9 + ((frame_count / 10 + i) % 4);
            setPixel(stars[i].x, stars[i].y, star_color);
        }

        /* Title */
        sprintf(stageText, "STAGE %d COMPLETE", current_stage);
        drawBigText(stageText, 15, 14);
        drawSmallText("UPGRADE SHOP", 115, 40, 11);

        /* Score/Money */
        sprintf(scoreText, "CREDITS: %ld", player.score);
        drawSmallText(scoreText, 115, 52, 14);

        /* Upgrades menu - using tiny text and tighter spacing */
        /* Color scheme: Green=Owned, Red=Can buy, Gray=Can't afford, White=Selected */

        /* Option 0: Max Health */
        cost = COST_HEALTH + (max_health_upgrades * 250);
        can_afford = player.score >= cost;
        sprintf(option, "MAX HEALTH +25 (%d)", cost);
        drawTinyText(option, 60, 64, shop_selected == 0 ? 15 : (can_afford ? 12 : 8));
        if (shop_selected == 0) drawTinyText(">", 50, 64, 14);

        /* Option 1: Fire Rate */
        cost = COST_FIRE_RATE + (fire_rate_upgrade * 1000);
        can_afford = player.score >= cost && fire_rate_upgrade < 3;
        sprintf(option, fire_rate_upgrade >= 3 ? "FIRE RATE - MAX" : "FIRE RATE Lv%d (%d)", fire_rate_upgrade + 1, cost);
        drawTinyText(option, 60, 73, shop_selected == 1 ? 15 : (fire_rate_upgrade >= 3 ? 10 : (can_afford ? 12 : 8)));
        if (shop_selected == 1) drawTinyText(">", 50, 73, 14);

        /* Option 2: Bullet Speed */
        cost = COST_BULLET_SPEED + (bullet_speed_upgrade * 500);
        can_afford = player.score >= cost && bullet_speed_upgrade < 3;
        sprintf(option, bullet_speed_upgrade >= 3 ? "BULLET SPD - MAX" : "BULLET SPD Lv%d (%d)", bullet_speed_upgrade + 1, cost);
        drawTinyText(option, 60, 82, shop_selected == 2 ? 15 : (bullet_speed_upgrade >= 3 ? 10 : (can_afford ? 12 : 8)));
        if (shop_selected == 2) drawTinyText(">", 50, 82, 14);

        /* Option 3: Auto Fire */
        cost = COST_AUTO_FIRE;
        can_afford = player.score >= cost && !auto_fire_upgrade;
        sprintf(option, auto_fire_upgrade ? "AUTO FIRE - OWNED" : "AUTO FIRE (%d)", cost);
        drawTinyText(option, 60, 91, shop_selected == 3 ? 15 : (auto_fire_upgrade ? 10 : (can_afford ? 12 : 8)));
        if (shop_selected == 3) drawTinyText(">", 50, 91, 14);

        /* Option 4: Spread Shot */
        cost = COST_SPREAD;
        can_afford = player.score >= cost && !spread_shot_upgrade;
        sprintf(option, spread_shot_upgrade ? "SPREAD SHOT - OWNED" : "SPREAD SHOT (%d)", cost);
        drawTinyText(option, 60, 100, shop_selected == 4 ? 15 : (spread_shot_upgrade ? 10 : (can_afford ? 12 : 8)));
        if (shop_selected == 4) drawTinyText(">", 50, 100, 14);

        /* Option 5: Damage Upgrade */
        cost = COST_DAMAGE;
        can_afford = player.score >= cost && !damage_upgrade;
        sprintf(option, damage_upgrade ? "DAMAGE +20% - OWNED" : "DAMAGE +20% (%d)", cost);
        drawTinyText(option, 60, 109, shop_selected == 5 ? 15 : (damage_upgrade ? 10 : (can_afford ? 12 : 8)));
        if (shop_selected == 5) drawTinyText(">", 50, 109, 14);

        /* Option 6: Missile Capacity */
        cost = COST_MISSILE + (missile_upgrade * 1500);
        can_afford = player.score >= cost && missile_upgrade < 2;
        sprintf(option, missile_upgrade >= 2 ? "MISSILES - MAX" : "MISSILES Lv%d (%d)", missile_upgrade + 1, cost);
        drawTinyText(option, 60, 118, shop_selected == 6 ? 15 : (missile_upgrade >= 2 ? 10 : (can_afford ? 12 : 8)));
        if (shop_selected == 6) drawTinyText(">", 50, 118, 14);

        /* Option 7: Continue */
        drawTinyText("CONTINUE TO NEXT STAGE", 60, 127, shop_selected == 7 ? 15 : 11);
        if (shop_selected == 7) drawTinyText(">", 50, 127, 14);

        /* Instructions */
        if ((clock() - start_time) > CLOCKS_PER_SEC) {
            drawTinyText("ARROWS: SELECT  SPACE: BUY", 70, SCREEN_HEIGHT - 15, 15);
        }

        updateMusic();  /* Update Gymnopédie music! */

        flipBuffer();
        delay(33);

        /* Handle input */
        if (keys[SC_UP]) {
            keys[SC_UP] = 0;
            shop_selected--;
            if (shop_selected < 0) shop_selected = 7;
            playTone(800, 8);
        }
        if (keys[SC_DOWN]) {
            keys[SC_DOWN] = 0;
            shop_selected++;
            if (shop_selected > 7) shop_selected = 0;
            playTone(800, 8);
        }
        if (keys[SC_SPACE] || keys[SC_ENTER]) {
            keys[SC_SPACE] = 0;
            keys[SC_ENTER] = 0;

            /* Continue selected */
            if (shop_selected == 7) {
                playTone(1000, 20);
                break;
            }

            /* Try to buy upgrade */
            if (shop_selected == 0) {
                /* Health upgrade */
                cost = COST_HEALTH + (max_health_upgrades * 250);
                if (player.score >= cost) {
                    player.score -= cost;
                    player.health += 25;
                    if (player.health > 100 + (max_health_upgrades * 25)) {
                        player.health = 100 + (max_health_upgrades * 25);
                    }
                    max_health_upgrades++;
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            } else if (shop_selected == 1 && fire_rate_upgrade < 3) {
                /* Fire rate upgrade */
                cost = COST_FIRE_RATE + (fire_rate_upgrade * 1000);
                if (player.score >= cost) {
                    player.score -= cost;
                    fire_rate_upgrade++;
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            } else if (shop_selected == 2 && bullet_speed_upgrade < 3) {
                /* Bullet speed upgrade */
                cost = COST_BULLET_SPEED + (bullet_speed_upgrade * 500);
                if (player.score >= cost) {
                    player.score -= cost;
                    bullet_speed_upgrade++;
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            } else if (shop_selected == 3 && !auto_fire_upgrade) {
                /* Auto fire */
                if (player.score >= COST_AUTO_FIRE) {
                    player.score -= COST_AUTO_FIRE;
                    auto_fire_upgrade = 1;
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            } else if (shop_selected == 4 && !spread_shot_upgrade) {
                /* Spread shot */
                if (player.score >= COST_SPREAD) {
                    player.score -= COST_SPREAD;
                    spread_shot_upgrade = 1;
                    spread_shot_active = 1;  /* Activate permanently */
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            } else if (shop_selected == 5 && !damage_upgrade) {
                /* Damage upgrade */
                if (player.score >= COST_DAMAGE) {
                    player.score -= COST_DAMAGE;
                    damage_upgrade = 1;
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            } else if (shop_selected == 6 && missile_upgrade < 2) {
                /* Missile capacity */
                cost = COST_MISSILE + (missile_upgrade * 1500);
                if (player.score >= cost) {
                    player.score -= cost;
                    missile_upgrade++;
                    playTone(1200, 30);
                } else {
                    playTone(400, 20);
                }
            }
        }
        if (keys[SC_ESC]) {
            keys[SC_ESC] = 0;
            break;
        }
    }

    /* Restore gameplay music when leaving shop */
    setMusicTrack(gameplayMusic, sizeof(gameplayMusic) / sizeof(Note));
    startMusic();
}

/* Show Game Over screen with final score */
void showVictoryScreen(void) {
    int i;
    char scoreText[40];
    char timeText[40];
    clock_t start_time = clock();
    int minutes, seconds;
    int firework_timer = 0;
    int explosion_timer = 0;
    unsigned char firework_colors[] = {12, 14, 10, 11, 13, 15};  /* Red, Yellow, Green, Cyan, Magenta, White */
    unsigned char explosion_colors[] = {12, 14, 10, 11, 6};  /* Red, Yellow, Green, Cyan, Orange */

    clearScreen(0);

    /* Initialize fireworks */
    initFireworks();

    /* Initialize particles for explosions */
    for (i = 0; i < MAX_PARTICLES; i++) {
        particles[i].active = 0;
    }

    /* Switch to victory music */
    setMusicTrack(victoryMusic, sizeof(victoryMusic) / sizeof(Note));
    if (!musicPlaying) {
        startMusic();
    }

    /* Clear ESC key state */
    keys[SC_ESC] = 0;

    /* Calculate final time */
    minutes = game_elapsed_seconds / 60;
    seconds = game_elapsed_seconds % 60;

    /* Victory screen with fireworks and explosions! */
    while (1) {
        clearScreen(0);  /* Clean black background */

        /* Launch new fireworks randomly */
        firework_timer++;
        if (firework_timer > 15) {  /* Launch every ~0.5 seconds */
            int x = 20 + rand() % (SCREEN_WIDTH - 40);  /* Random X position */
            int y = SCREEN_HEIGHT - 10;  /* Start from bottom */
            unsigned char color = firework_colors[rand() % 6];
            launchFirework(x, y, color);
            firework_timer = 0;
        }

        /* Spawn random explosions in background */
        explosion_timer++;
        if (explosion_timer > 20) {  /* Explosion every ~0.66 seconds */
            int ex_x = 30 + rand() % (SCREEN_WIDTH - 60);
            int ex_y = 20 + rand() % (SCREEN_HEIGHT - 80);  /* Avoid text areas */
            unsigned char ex_color = explosion_colors[rand() % 5];
            spawnExplosion(ex_x, ex_y, ex_color);
            explosion_timer = 0;
        }

        /* Update and draw fireworks */
        updateFireworks();
        drawFireworks();

        /* Update and draw explosion particles */
        for (i = 0; i < MAX_PARTICLES; i++) {
            if (particles[i].active) {
                particles[i].x += particles[i].vx;
                particles[i].y += particles[i].vy;
                particles[i].life--;

                if (particles[i].life <= 0) {
                    particles[i].active = 0;
                } else {
                    setPixel(particles[i].x, particles[i].y, particles[i].color);
                }
            }
        }

        /* Update music */
        updateMusic();

        /* Title - moved up by 20 pixels */
        drawBigText("VICTORY!", SCREEN_HEIGHT / 2 - 60, 14);

        /* Boss defeated message - moved up */
        drawSmallTextCentered("BOSS DEFEATED!", SCREEN_HEIGHT / 2 - 35, 10);

        /* Final Score - moved up */
        sprintf(scoreText, "FINAL SCORE: %ld", player.score);
        drawBigText(scoreText, SCREEN_HEIGHT / 2 - 15, 15);

        /* Time - moved up */
        sprintf(timeText, "TIME: %02d:%02d", minutes, seconds);
        drawSmallTextCentered(timeText, SCREEN_HEIGHT / 2 + 10, 11);

        /* Congratulations - moved up */
        drawSmallTextCentered("CONGRATULATIONS!", SCREEN_HEIGHT / 2 + 30, 12);
        drawSmallTextCentered("COSMIC RUSH 2 8086", SCREEN_HEIGHT / 2 + 40, 14);

        /* Show message after 2 seconds */
        if ((clock() - start_time) > CLOCKS_PER_SEC * 2) {
            drawSmallTextCentered("PRESS ESC/SPACE TO EXIT", SCREEN_HEIGHT - 20, 15);
        }

        flipBuffer();
        delay(33);  /* ~30 FPS */

        /* ESC or SPACE exits */
        if (keys[SC_ESC] || keys[SC_SPACE]) break;
    }
}

void showGameOverScreen(void) {
    int i;
    char scoreText[40];
    clock_t start_time = clock();

    clearScreen(0);

    /* Clear ESC key state */
    keys[SC_ESC] = 0;

    /* Draw animated stars background - wait for ESC only */
    while (1) {
        /* Draw red stars background */
        for (i = 0; i < 100; i++) {
            setPixel(stars[i].x, stars[i].y, 4 + (stars[i].color % 4));
            stars[i].x -= stars[i].speed;
            if (stars[i].x < 0) {
                stars[i].x = SCREEN_WIDTH;
            }
        }

        /* Title */
        drawBigText("GAME OVER", SCREEN_HEIGHT / 2 - 30, 12);

        /* No continues */
        drawSmallText("NO CONTINUES REMAINING", 100, SCREEN_HEIGHT / 2 - 5, 8);

        /* Final Score */
        sprintf(scoreText, "FINAL SCORE: %ld", player.score);
        drawBigText(scoreText, SCREEN_HEIGHT / 2 + 15, 15);

        /* Thanks message */
        drawSmallText("THANKS FOR PLAYING!", 105, SCREEN_HEIGHT / 2 + 45, 11);
        drawSmallText("COSMIC RUSH 2 8086", 105, SCREEN_HEIGHT / 2 + 55, 14);

        /* Show message after 2 seconds */
        if ((clock() - start_time) > CLOCKS_PER_SEC * 2) {
            drawSmallText("PRESS ESC/SPACE TO EXIT", 105, SCREEN_HEIGHT - 20, 15);
        }

        flipBuffer();
        delay(33);  /* ~30 FPS */

        /* ESC or SPACE exits */
        if (keys[SC_ESC] || keys[SC_SPACE]) break;
    }
}

void gameLoop(void) {
    clock_t last_time, current_time;
    int frame_delay = CLOCKS_PER_SEC / 30;
    int i;

    /* Stop music when gameplay starts */
    stopMusic();

    last_time = clock();
    game_start_time = clock();  /* Initialize game timer */

    while (!game_over) {
        handleInput();
        updateGame();
        /* No music during gameplay - only in intro */
        renderGame();

        do {
            current_time = clock();
        } while ((current_time - last_time) < frame_delay);
        last_time = current_time;

        /* Check if boss was defeated */
        if (boss_defeated) {
            game_over = 1;  /* End game loop */
        }

        /* Check if player died */
        if (player.health <= 0) {
            stopMusic(); /* Stop music during continue screen */

            if (continues_remaining > 0) {
                /* Show continue screen */
                if (showContinueScreen()) {
                    /* Player chose to continue */
                    player.health = 100;
                    player.x = 30;
                    player.y = SCREEN_HEIGHT / 2 - 8;

                    /* Clear enemies and bullets */
                    for (i = 0; i < MAX_ENEMIES; i++) {
                        enemies[i].active = 0;
                    }
                    for (i = 0; i < MAX_BULLETS; i++) {
                        bullets[i].active = 0;
                    }

                    /* No music during gameplay */
                    last_time = clock();
                } else {
                    /* Player chose game over or timeout */
                    game_over = 1;
                }
            } else {
                /* No continues left */
                game_over = 1;
            }
        }
    }

    /* Stop music when game ends */
    stopMusic();
}

int main(void) {
    srand((unsigned)time(NULL));

    /* Allocate double buffer BEFORE setting video mode */
    buffer = (unsigned char far *)_fmalloc(SCREEN_WIDTH * SCREEN_HEIGHT);
    if (buffer == NULL) {
        printf("Error: Could not allocate video buffer (64000 bytes)\n");
        return 1;
    }

    /* Install keyboard handler */
    install_keyboard();

    setMode13h();

    /* Initialize stars for intro */
    initGame();

    /* Start background music from the beginning */
    startMusic();

    /* Show intro sequence */
    showIntroJustgames();

    /* Clear ESC key state */
    keys[SC_ESC] = 0;

    showIntroTitle();

    keys[SC_ESC] = 0;

    showStageAnnouncement();

    keys[SC_ESC] = 0;

    /* Re-initialize game after intro */
    initGame();

    /* Main game loop - play through all stages */
    while (1) {
        /* Start game */
        gameLoop();

        /* Check if player won or lost */
        if (boss_defeated && !quit_to_menu) {
            /* Boss defeated! */
            soundExplosion();  /* Victory sound */

            /* Check if this was the final stage */
            if (current_stage >= max_stage) {
                /* Final victory - show victory screen */
                showVictoryScreen();
                break;  /* Exit loop after victory */
            } else {
                /* Show upgrade shop */
                showUpgradeShop();

                /* Advance to next stage */
                current_stage++;
                boss_defeated = 0;
                stage_complete = 0;

                /* Reset for next stage */
                boss.active = 0;

                /* Show next stage announcement */
                showStageAnnouncement();

                /* Re-initialize game for next stage */
                initGame();

                /* Reset game timer for next stage */
                game_start_time = clock();

                /* Continue to next stage (loop will call gameLoop again) */
            }
        } else {
            /* Game over or ESC pressed */
            soundGameOver();
            showGameOverScreen();
            break;  /* Exit loop */
        }
    }

    /* Return to text mode */
    setTextMode();

    /* Restore keyboard handler */
    restore_keyboard();

    /* Free video buffer */
    if (buffer != NULL) {
        _ffree(buffer);
    }

    return 0;
}
