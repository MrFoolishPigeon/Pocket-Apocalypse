// ----------------------------------------------------------------------
// Pocket Apocalypse (V127 - New Scaling)
// Fixes: 
// 1. **New Speed Scaling:** Zombie move delay starts at 45 and is divided
//    by 1.0845 every time a pellet is collected to reach 20 exactly at the end.
// 2. **New Minimum Speed:** Zombie delay now bottoms out at 20 frames.
// 3. Previous Fixes Maintained: Precise scaling, player dies in bomb blast.
// ----------------------------------------------------------------------

#include <MeggyJrSimple.h> 

const byte SCREEN_WIDTH = 8;
const byte SCREEN_HEIGHT = 8;

// COLOR SCHEME:
const byte COLOR_PLAYER = White;   
const byte COLOR_ZOMBIE = Red;     
const byte COLOR_HIT = Yellow;     
const byte COLOR_PELLET = Orange;  
const byte COLOR_BAIT_BOMB = Yellow; 
const byte COLOR_MISSILE = Blue;   
const byte COLOR_VICTORY = Green; 

// GAME CONSTANTS
const int ZOMBIE_MOVE_DELAY_BASE = 45;  // *V127 CHANGE* New base delay
const int ZOMBIE_MOVE_DELAY_MIN = 20;   // *V127 CHANGE* New minimum delay
const float ZOMBIE_SPEED_FACTOR = 1.0845f; // *V127 CHANGE* New divisor (2.25^(1/10))
const int DEATH_RESET_FRAMES = 100; // Total duration of the death sequence
const int FLASH_RATE_FRAMES = 3; 
const int VICTORY_FLASH_RATE = 15; 
const int PELLET_TRANSFORM_DELAY = 75; 
const int TRANSFORM_FLASH_RATE = 5;     
const int MISSILE_SPEED_DELAY = 2; 
const int GAME_SPEED_DELAY = 20;
const byte MAX_ZOMBIES = 9; 
const byte MAX_MISSILES = 1; 
const byte MAX_DYING_ZOMBIES = 9; 
const int ZOMBIE_DEATH_FLASH_TIME = 6; 
const byte POWERUP_THRESHOLD = 3; 
const byte MAX_PELLETS_TO_WIN = 10; 
const byte MISSILE_MAX_POSSIBLE_HITS = 5; 
const int VICTORY_FLASH_FRAMES = 150; 
const int VICTORY_MIN_DISPLAY_FRAMES = 200; 
const byte SCORE_TEST_CYCLE_LENGTH = 3; 
const long MOVE_INTERVAL_MS = 100; 

// BAIT BOMB CONSTANTS
const byte BOMB_RADIUS_SQ = 16; 
const int BOMB_FUSE_TIME = 100; 
const int EXPLOSION_TIME = 10;  

// ----------------------------------------------------------------------
// 2. DATA STRUCTURES & ENUMS
// ----------------------------------------------------------------------

// ENUMERATION for Power-up Tracking
enum PowerUpType {
    NONE,
    MISSILE,
    BAIT_BOMB
};

struct GameEntity {
  byte x;   
  byte y;   
  bool active; 
};

struct Missile {
  byte x;
  byte y;
  int target_x;
  int target_y;
  bool active;
  byte target_zombie_index;
  byte hit_zombie_mask;
  byte hit_count; 
  byte hit_limit; 
  bool returning;
};

struct PowerPellet {
  byte x;
  byte y;
  bool active; 
};

struct PelletZombieTimer {
  byte x;
  byte y;
  bool active; 
  int timer;
};

struct PowerUp {
    byte x;
    byte y;
    bool active;
    PowerUpType type; // Missile or Bait Bomb pick-up item
};

struct DyingZombie {
    byte x;
    byte y;
    int timer; 
    bool active;
};

struct BaitBomb {
    byte x;
    byte y;
    bool active;
    int timer;
    bool exploded;
};

GameEntity player;
GameEntity zombies[MAX_ZOMBIES]; 
Missile missiles[MAX_MISSILES];
PowerPellet pellet;
PelletZombieTimer zombie_timer; 
PelletZombieTimer zombie_timer_2; 
PelletZombieTimer zombie_timer_3; 
PowerUp powerUp;
DyingZombie dying_zombies[MAX_DYING_ZOMBIES];
BaitBomb baitBomb;
                
int frame_counter = 0; 
int spawn_timer_frames = 0; 
int death_timer_frames = 0;                       
bool player_hit = false; 
bool win_condition_met = false; 
unsigned long last_move_time = 0; 

// VARIABLES FOR VISUAL DASH
byte player_target_x = 0;
byte player_target_y = 0;
bool isDashing = false; 

// Variables for scoring/power-ups
byte total_pellets_collected = 0; 
byte current_pellet_streak = 0; 
PowerUpType current_power_up = NONE; // Tracks held power-up
bool score_led_flashing = false; 
int score_flash_timer = 0;
const byte SCORE_LEDS_MASK = 0b00000111; 

// Variables for debouncing 
bool prev_Button_B = false;                       
bool prev_Button_A = false; 

// Added for FEELING of Randomness (Bias Correction)
PowerUpType last_powerup_spawned = NONE; // Tracks the type of the last power-up item that spawned

// ----------------------------------------------------------------------
// 3. FUNCTION PROTOTYPES
// ----------------------------------------------------------------------
void resetGame();
void handleInput();
void movePlayerContinuous(); 
void movePlayerDash(); 
void moveZombies();
void moveMissiles();
void updateDyingZombies();
void updateZombieTimer(); 
void updateBaitBomb(); 
void checkPelletPowerUpCollision(); 
void checkPlayerVsZombieCollision(); 
void drawScore();
void drawGame();
void playVictoryTheme(); 
// Helper Prototypes
byte countActiveZombies(); 
byte findInactiveZombieIndex();
byte findNearestUnhitZombie(byte start_x, byte start_y, byte hit_mask);
bool isOccupied(byte check_x, byte check_y, byte moving_zombie_index); 
void spawnZombieAt(byte x, byte y);
void spawnPellet();
void spawnPowerUp();
byte findInactiveDyingZombieIndex();
bool isPlayerInCorner();

// ----------------------------------------------------------------------
// 4. INITIAL SETUP (runs once)
// ----------------------------------------------------------------------
void setup() {
  MeggyJrSimpleSetup(); 
  randomSeed(analogRead(0)); 
  resetGame();
}

// ----------------------------------------------------------------------
// 5. MAIN GAME LOOP (runs continuously)
// ----------------------------------------------------------------------
void loop() {
  frame_counter++;
  
  // 1. Check/Poll buttons *before* handling game logic
  CheckButtonsPress(); 
  
  if (!player_hit && !win_condition_met) { 
    // --- NORMAL GAME LOGIC ---
    spawn_timer_frames++; 
    
    handleInput(); 
    movePlayerContinuous(); 

    movePlayerDash(); 
    updateZombieTimer();
    updateBaitBomb(); 
    moveZombies(); 
    moveMissiles(); 
    updateDyingZombies();
    
    checkPelletPowerUpCollision(); 
    
    if (!isDashing) { 
        checkPlayerVsZombieCollision();
    }
    
    // Update Score LED Flasher
    if (score_led_flashing) {
        score_flash_timer--;
        if (score_flash_timer <= 0) {
            score_led_flashing = false;
        }
    }


  } else {
    // --- WIN CONDITION OR DEATH RESET (Player Hit Logic Added) ---
    
    if (win_condition_met) {
        death_timer_frames++; 
        
        // VICTORY DEADZONE LOGIC
        if (death_timer_frames >= VICTORY_MIN_DISPLAY_FRAMES) {
             if (Button_A || Button_B || Button_Up || Button_Down || Button_Left || Button_Right) {
                 resetGame();
             }
        }
    } else {
        // Death reset
        death_timer_frames++;

        // PHASE 1: HIT (Display solid red and start sound)
        if (death_timer_frames == 1) { 
            Tone_Start(1500, 1000); // Start the death sound
        }
        
        // PHASE 2 & 3: FLASHING & RESET
        if (death_timer_frames >= DEATH_RESET_FRAMES) {
            Tone_Start(0, 0); // Stop sound before reset
            resetGame();
        }
    }
  }

  drawGame();
  
  delay(GAME_SPEED_DELAY); 
}

// ----------------------------------------------------------------------
// 6. FUNCTION DEFINITIONS 
// ----------------------------------------------------------------------

void resetGame() {
  player.x = 3; player.y = 3; player.active = true; player_hit = false; 
  total_pellets_collected = 0; 
  win_condition_met = false; 
  current_pellet_streak = 0;
  current_power_up = NONE; // Reset held power-up
  isDashing = false;
  player_target_x = player.x; 
  player_target_y = player.y;
  score_led_flashing = false;
  score_flash_timer = 0;
  last_move_time = 0; 
  last_powerup_spawned = NONE; // Reset bias correction tracker

  for (byte i = 0; i < MAX_ZOMBIES; i++) { zombies[i].active = false; }
  for (byte i = 0; i < MAX_MISSILES; i++) { missiles[i].active = false; }
  for (byte i = 0; i < MAX_DYING_ZOMBIES; i++) { dying_zombies[i].active = false; }
  
  pellet.active = false; 
  zombie_timer.active = false; 
  zombie_timer_2.active = false; 
  zombie_timer_3.active = false; 
  powerUp.active = false;
  baitBomb.active = false; 

  spawnPellet(); 

  spawn_timer_frames = 0;
  frame_counter = 0;
  death_timer_frames = 0;   
  
  Tone_Start(0, 0);          
}

// --- PLAYER INPUT (Dash and Power-up use) ---
void handleInput() {
  
  // Debounce A and B buttons
  bool b_pressed = Button_B && !prev_Button_B; // Button B = Power-up Use (Fire/Drop)
  bool a_pressed = Button_A && !prev_Button_A; // Button A = Corner Dash
  
  prev_Button_A = Button_A;
  prev_Button_B = Button_B;
  
  if (player_hit || win_condition_met) {
    return; 
  }

  if (player.x == player_target_x && player.y == player_target_y) { 
    isDashing = false; 
  }
  
  // 1. CORNER DASH LOGIC (Button_A)
  if (!isDashing && a_pressed && isPlayerInCorner()) { 
      
      if (player.x == 0 && player.y == 0) { player_target_x = SCREEN_WIDTH - 1; player_target_y = SCREEN_HEIGHT - 1; }
      else if (player.x == 0 && player.y == SCREEN_HEIGHT - 1) { player_target_x = SCREEN_WIDTH - 1; player_target_y = 0; } 
      else if (player.x == SCREEN_WIDTH - 1 && player.y == SCREEN_HEIGHT - 1) { player_target_x = 0; player_target_y = 0; }
      else if (player.x == SCREEN_WIDTH - 1 && player.y == 0) { player_target_x = 0; player_target_y = SCREEN_HEIGHT - 1; }

      isDashing = true; 
      Tone_Start(3000, 20); 
      last_move_time = millis(); 
      return; 
  }

  // 2. POWER-UP USE Logic (Button_B)
  if (b_pressed && !isDashing) { 
      
      if (current_power_up == BAIT_BOMB && !baitBomb.active) {
          // DROP BAIT BOMB
          baitBomb.x = player.x;
          baitBomb.y = player.y;
          baitBomb.active = true;
          baitBomb.timer = BOMB_FUSE_TIME; 
          baitBomb.exploded = false;
          
          current_power_up = NONE; 
          Tone_Start(100, 50); 

      } else if (current_power_up == MISSILE) {
          // FIRE MISSILE
          byte missile_index = 0;
          if (!missiles[missile_index].active) {
              
              missiles[missile_index].x = player.x;
              missiles[missile_index].y = player.y;
              missiles[missile_index].active = true;
              missiles[missile_index].returning = false;
              missiles[missile_index].hit_zombie_mask = 0;
              missiles[missile_index].hit_count = 0; 
              
              byte active_zombies = countActiveZombies();
              missiles[missile_index].hit_limit = (active_zombies + 1) / 2; 

              byte nearest_zombie = findNearestUnhitZombie(player.x, player.y, 0);
              
              if (nearest_zombie < MAX_ZOMBIES) {
                  missiles[missile_index].target_zombie_index = nearest_zombie;
                  missiles[missile_index].target_x = zombies[nearest_zombie].x;
                  missiles[missile_index].target_y = zombies[nearest_zombie].y;
              } else {
                  missiles[missile_index].returning = true;
                  missiles[missile_index].target_x = player.x;
                  missiles[missile_index].target_y = player.y;
              }
              current_power_up = NONE; // Use up the power-up
              Tone_Start(2000, 50); 
          }
      }
  }
}

// --- PLAYER CONTINUOUS MOVEMENT ---
void movePlayerContinuous() {
    
    if (millis() - last_move_time < MOVE_INTERVAL_MS) {
        return; 
    }
    
    if (!isDashing) {
        int dx = 0; 
        int dy = 0;
        bool move_made = false;
        
        if (Button_Up) { dy = 1; move_made = true; } 
        else if (Button_Down) { dy = -1; move_made = true; }
      
        if (!move_made) {
          if (Button_Left) { dx = -1; move_made = true; } 
          else if (Button_Right) { dx = 1; move_made = true; }
        }
        
        if (move_made) {
          byte new_player_x = player.x + dx;
          byte new_player_y = player.y + dy;
          
          if (new_player_x < SCREEN_WIDTH && new_player_x >= 0) { player.x = new_player_x; }
          if (new_player_y < SCREEN_HEIGHT && new_player_y >= 0) { player.y = new_player_y; }
  
          last_move_time = millis(); 
        }
    }
}

// --- PLAYER DASH MOVEMENT ---
void movePlayerDash() {
    if (isDashing) {
        if (player.x == player_target_x && player.y == player_target_y) {
            isDashing = false; 
            Tone_Start(5000, 10); 
            return;
        }

        int dx = player_target_x - player.x;
        int dy = player_target_y - player.y;
        
        if (dx > 0) player.x++;
        else if (dx < 0) player.x--; 
        
        if (dy > 0) player.y++;
        else if (dy < 0) player.y--;
    }
}

// --- ZOMBIE AI MOVEMENT (SCORE-BASED SPEED) ---
void moveZombies() {
  
  // --- DYNAMIC SPEED CALCULATION (V127 CHANGE) ---
  float current_delay_float = (float)ZOMBIE_MOVE_DELAY_BASE;
  
  // Apply 1/F reduction for every pellet collected
  for (byte i = 0; i < total_pellets_collected; i++) {
      current_delay_float /= ZOMBIE_SPEED_FACTOR; // *V127 CHANGE* - Using the new precise factor
  }
  
  // Clamp the delay to the defined minimum
  int current_move_delay = (int)current_delay_float;
  if (current_move_delay < ZOMBIE_MOVE_DELAY_MIN) {
    current_move_delay = ZOMBIE_MOVE_DELAY_MIN; 
  }
  // ---------------------------------------------


  for (byte i = 0; i < MAX_ZOMBIES; i++) {
    if (zombies[i].active && frame_counter % current_move_delay == 0) {
      
      byte target_x = player.x; 
      byte target_y = player.y;
      
      // AI PRIORITY: CHASE BOMB (If active and within radius)
      if (baitBomb.active && !baitBomb.exploded) {
          int dx_bomb = zombies[i].x - baitBomb.x;
          int dy_bomb = zombies[i].y - baitBomb.y;
          int dist_sq_bomb = dx_bomb * dx_bomb + dy_bomb * dy_bomb;
          
          if (dist_sq_bomb <= BOMB_RADIUS_SQ) {
              target_x = baitBomb.x;
              target_y = baitBomb.y;
          }
      }
      
      int desired_dx = 0;
      int desired_dy = 0;
      
      // 2. CHASE TARGET
      if (zombies[i].x < target_x) desired_dx = 1; 
      else if (zombies[i].x > target_x) desired_dx = -1;
      
      if (zombies[i].y < target_y) desired_dy = 1; 
      else if (zombies[i].y > target_y) desired_dy = -1;
      
      // --- ZOMBIE MOVEMENT EXECUTION (V122 UNSTUCK LOGIC) ---
      bool moved = false;
      
      // 1. Try Chase/Target Move First
      if (desired_dx != 0 || desired_dy != 0) {
          byte new_x = zombies[i].x + desired_dx;
          byte new_y = zombies[i].y + desired_dy;
          
          // Check if the desired spot is available (respect boundaries and obstacles)
          if (new_x < SCREEN_WIDTH && new_x >= 0 && 
              new_y < SCREEN_HEIGHT && new_y >= 0 &&
              !isOccupied(new_x, new_y, i)) 
          {
              zombies[i].x = new_x;
              zombies[i].y = new_y;
              moved = true;
          }
      }

      // 2. FALLBACK: If primary movement failed (e.g., blocked), try random movement
      if (!moved) {
          // Attempt up to 10 random moves to find a legal spot
          for (int attempt = 0; attempt < 10; attempt++) {
              int rand_dx = 0;
              int rand_dy = 0;
              
              byte rand_move = random(4); // 0=Left, 1=Right, 2=Up, 3=Down
              if (rand_move == 0) rand_dx = -1;
              else if (rand_move == 1) rand_dx = 1;
              else if (rand_move == 2) rand_dy = 1; // Assuming y increases upwards
              else if (rand_move == 3) rand_dy = -1; // Assuming y decreases downwards
    
              byte new_x = zombies[i].x + rand_dx;
              byte new_y = zombies[i].y + rand_dy;
    
              // Check if the random spot is available (respect boundaries and obstacles)
              if (new_x < SCREEN_WIDTH && new_x >= 0 && 
                  new_y < SCREEN_HEIGHT && new_y >= 0 &&
                  !isOccupied(new_x, new_y, i)) 
              {
                  zombies[i].x = new_x;
                  zombies[i].y = new_y;
                  moved = true;
                  break; 
              }
          }
      }
    }
  }
}

// --- MISSILE LOGIC (REINSTATED) ---
void moveMissiles() {
    for (byte i = 0; i < MAX_MISSILES; i++) {
        if (missiles[i].active && frame_counter % MISSILE_SPEED_DELAY == 0) {
            
            if (missiles[i].returning) {
                missiles[i].target_x = player.x;
                missiles[i].target_y = player.y;
            }

            int dx = missiles[i].target_x - missiles[i].x;
            int dy = missiles[i].target_y - missiles[i].y;

            if (dx == 0 && dy == 0) {
                
                if (missiles[i].returning) {
                    missiles[i].active = false;
                    Tone_Start(3000, 50); 
                    
                } else {
                    // DYNAMIC HIT LIMIT CHECK 
                    if (missiles[i].hit_count < missiles[i].hit_limit) { 
                        
                        byte hit_index = missiles[i].target_zombie_index;
                        if (hit_index < MAX_ZOMBIES) {
                            
                            byte dying_index = findInactiveDyingZombieIndex();
                            if (dying_index < MAX_DYING_ZOMBIES) {
                                dying_zombies[dying_index].x = zombies[hit_index].x;
                                dying_zombies[dying_index].y = zombies[hit_index].y;
                                dying_zombies[dying_index].timer = ZOMBIE_DEATH_FLASH_TIME;
                                dying_zombies[dying_index].active = true;
                            }
                            
                            zombies[hit_index].active = false; 
                            missiles[i].hit_zombie_mask |= (1 << hit_index);
                            missiles[i].hit_count++; 
                            Tone_Start(1500, 50); 
                        }
                    }
                    
                    // Find next target OR start return
                    byte next_index;
                    if (missiles[i].hit_count < missiles[i].hit_limit) { 
                         next_index = findNearestUnhitZombie(missiles[i].x, missiles[i].y, missiles[i].hit_zombie_mask);
                    } else {
                         next_index = MAX_ZOMBIES; // Force return
                    }
                    

                    if (next_index < MAX_ZOMBIES) {
                        missiles[i].target_zombie_index = next_index;
                        missiles[i].target_x = zombies[next_index].x;
                        missiles[i].target_y = zombies[next_index].y;
                    } else {
                        missiles[i].returning = true;
                        missiles[i].target_x = player.x;
                        missiles[i].target_y = player.y;
                    }
                }
            } else {
                if (dx > 0) missiles[i].x++;
                else if (dx < 0) missiles[i].x--;
                
                if (dy > 0) missiles[i].y++;
                else if (dy < 0) missiles[i].y--;
            }
        }
    }
}

// --- ZOMBIE DEATH FLASH UPDATE ---
void updateDyingZombies() {
    for (byte i = 0; i < MAX_DYING_ZOMBIES; i++) {
        if (dying_zombies[i].active) {
            dying_zombies[i].timer--;
            if (dying_zombies[i].timer <= 0) {
                dying_zombies[i].active = false;
            }
        }
    }
}

// --- ZOMBIE TIMER UPDATE (Zombie Spawn After Delay) ---
void updateZombieTimer() {
    // Timer 1
    if (zombie_timer.active) {
        zombie_timer.timer--;
        if (zombie_timer.timer <= 0) {
            zombie_timer.active = false;
            spawnZombieAt(zombie_timer.x, zombie_timer.y); 
        }
    }

    // Timer 2
    if (zombie_timer_2.active) {
        zombie_timer_2.timer--;
        if (zombie_timer_2.timer <= 0) {
            zombie_timer_2.active = false;
            spawnZombieAt(zombie_timer_2.x, zombie_timer_2.y); 
        }
    }
    
    // Timer 3
    if (zombie_timer_3.active) {
        zombie_timer_3.timer--;
        if (zombie_timer_3.timer <= 0) {
            zombie_timer_3.active = false;
            spawnZombieAt(zombie_timer_3.x, zombie_timer_3.y); 
        }
    }
}

// --- BAIT BOMB LOGIC ---
void updateBaitBomb() {
    if (!baitBomb.active) return;

    if (!baitBomb.exploded) {
        // FUSE COUNTDOWN
        baitBomb.timer--;
        
        if (baitBomb.timer < 30 && baitBomb.timer % 4 == 0) { 
            Tone_Start(500, 10); 
        } else if (baitBomb.timer % 20 == 0) { 
            Tone_Start(200, 20); 
        }
        
        // EXPLOSION TRIGGER
        if (baitBomb.timer <= 0) {
            baitBomb.exploded = true;
            baitBomb.timer = EXPLOSION_TIME; 
            Tone_Start(4000, 50); 
            
            // --- PLAYER DAMAGE CHECK ---
            int dx_player = abs(player.x - baitBomb.x);
            int dy_player = abs(player.y - baitBomb.y);
            
            // 1. Check Core 3x3 Hit (dx <= 1 and dy <= 1, including the center bomb spot)
            bool player_hit_core = (dx_player <= 1 && dy_player <= 1);

            // 2. Check Extended Ray Hit (dx == 2 and dy == 0) OR (dx == 0 and dy == 2)
            bool player_hit_ray = ((dx_player == 2 && dy_player == 0) || (dx_player == 0 && dy_player == 2));
            
            if (player_hit_core || player_hit_ray) {
                player_hit = true; 
            }
            // ----------------------------------------

            // DAMAGE ZOMBIES
            for (byte i = 0; i < MAX_ZOMBIES; i++) {
                if (zombies[i].active) {
                    
                    int dx = abs(zombies[i].x - baitBomb.x);
                    int dy = abs(zombies[i].y - baitBomb.y);
                    
                    bool hit = false;
                    
                    // 1. Core 3x3 Hit (dx <= 1 and dy <= 1, but not the center bomb spot)
                    if (dx <= 1 && dy <= 1) {
                        if (!(dx == 0 && dy == 0)) {
                           hit = true;
                        }
                    }
                    
                    // 2. Extended Ray Hit (dx == 2 and dy == 0) OR (dx == 0 and dy == 2)
                    if ((dx == 2 && dy == 0) || (dx == 0 && dy == 2)) {
                        hit = true;
                    }
                    
                    if (hit) {
                        // Kill the zombie
                        byte dying_index = findInactiveDyingZombieIndex();
                        if (dying_index < MAX_DYING_ZOMBIES) {
                            dying_zombies[dying_index].x = zombies[i].x;
                            dying_zombies[dying_index].y = zombies[i].y;
                            dying_zombies[dying_index].timer = ZOMBIE_DEATH_FLASH_TIME;
                            dying_zombies[dying_index].active = true;
                        }
                        zombies[i].active = false; 
                        Tone_Start(1500, 10); 
                    }
                }
            }
        }
    } else {
        // EXPLOSION FLASH COUNTDOWN
        baitBomb.timer--;
        if (baitBomb.timer <= 0) {
            baitBomb.active = false; 
        }
    }
}

// --- COLLISION CHECK (Pellet and Power Up) ---
void checkPelletPowerUpCollision() {
  
  if (isDashing) {
      return; 
  }
  
  // 1. Player vs. Power Up Check (Collected)
  if (powerUp.active && player.active) {
      if (player.x == powerUp.x && player.y == powerUp.y) {
          
          // ANTI-STACKING LOGIC: Only collect if slot is NONE
          if (current_power_up == NONE) {
            current_power_up = powerUp.type; // Set held item type
            powerUp.active = false;
            Tone_Start(3000, 50); 
          }
      }
  }

  // 2. Player vs. Pellet Check (Collected)
  if (pellet.active && player.active) {
    if (player.x == pellet.x && player.y == pellet.y) {
        
        Tone_Start(1000, 50); 

        byte collected_x = pellet.x;
        byte collected_y = pellet.y;
        
        pellet.active = false;
        spawnPellet(); 

        if (!zombie_timer.active) {
            zombie_timer.x = collected_x;
            zombie_timer.y = collected_y;
            zombie_timer.active = true;
            zombie_timer.timer = PELLET_TRANSFORM_DELAY;
        } 
        else if (!zombie_timer_2.active) { 
            zombie_timer_2.x = collected_x;
            zombie_timer_2.y = collected_y;
            zombie_timer_2.active = true;
            zombie_timer_2.timer = PELLET_TRANSFORM_DELAY;
        } 
        else if (!zombie_timer_3.active) { 
            zombie_timer_3.x = collected_x;
            zombie_timer_3.y = collected_y;
            zombie_timer_3.active = true;
            zombie_timer_3.timer = PELLET_TRANSFORM_DELAY;
        }
        
        // SCORE TRACKING
        total_pellets_collected++; 
        
        current_pellet_streak++;
        if (current_pellet_streak >= SCORE_TEST_CYCLE_LENGTH) {
            score_led_flashing = true;
            score_flash_timer = 20; 
            current_pellet_streak = 0; 
        }
        
        // POWER-UP RESPAWN 
        if (total_pellets_collected % POWERUP_THRESHOLD == 0) {
            spawnPowerUp();
        }
        
        // Check for VICTORY
        if (total_pellets_collected >= MAX_PELLETS_TO_WIN) { 
            win_condition_met = true;
            playVictoryTheme();
            return; 
        }
    }
  }
}

// --- COLLISION CHECK (Player vs. Zombie Death) ---
void checkPlayerVsZombieCollision() {
    for (byte i = 0; i < MAX_ZOMBIES; i++) {
        if (zombies[i].active && player.active) {
            if (zombies[i].x == player.x && zombies[i].y == player.y) {
                player_hit = true; 
                return; // Set the flag, let loop() handle the timing/sound/reset
            }
        }
    }
}


// --- DRAWING ---

void drawScore() {
    byte score_mask = 0;
    
    if (score_led_flashing) {
        if (frame_counter % 2 == 0) {
            score_mask = SCORE_LEDS_MASK; 
        } else {
            score_mask = 0; 
        }
    } else {
        score_mask = (1 << current_pellet_streak) - 1; 
    }
    
    SetAuxLEDs(score_mask); 
}

void drawGame() {
  if (win_condition_met) {
      ClearSlate();
      
      if (death_timer_frames < VICTORY_FLASH_FRAMES) { 
          if (frame_counter % (VICTORY_FLASH_RATE * 2) < VICTORY_FLASH_RATE) { 
              for (byte x = 0; x < SCREEN_WIDTH; x++) {
                  for (byte y = 0; y < SCREEN_HEIGHT; y++) {
                      DrawPx(x, y, COLOR_VICTORY); 
                  }
              }
          } 
      } else {
          // DRAW GREEN SMILEY FACE 😃
          DrawPx(2, 5, COLOR_VICTORY); 
          DrawPx(5, 5, COLOR_VICTORY); 
          DrawPx(3, 2, COLOR_VICTORY); 
          DrawPx(2, 2, COLOR_VICTORY); 
          DrawPx(5, 2, COLOR_VICTORY); 
          DrawPx(4, 2, COLOR_VICTORY); 
          DrawPx(6, 3, COLOR_VICTORY); 
          DrawPx(1, 3, COLOR_VICTORY); 
      }
      
      DisplaySlate();
      return; 
  }
  
  // --- NORMAL GAME DRAWING ---
  ClearSlate(); 
  
  // 1. Draw Power Pellet (Orange)
  if (pellet.active) {
      DrawPx(pellet.x, pellet.y, COLOR_PELLET);
  }

  // 2. Draw TRANSFORMING Pellets 
  auto draw_transforming_pellet = [](PelletZombieTimer& timer) {
      if (timer.active) {
          byte pellet_color = COLOR_PELLET;
          if (frame_counter % (TRANSFORM_FLASH_RATE * 2) < TRANSFORM_FLASH_RATE) {
              pellet_color = COLOR_ZOMBIE; 
          } else {
              pellet_color = COLOR_PELLET; 
          }
          DrawPx(timer.x, timer.y, pellet_color);
      }
  };
  draw_transforming_pellet(zombie_timer);
  draw_transforming_pellet(zombie_timer_2); 
  draw_transforming_pellet(zombie_timer_3); 

  // 3. Draw Power Up (The pick-up item)
  if (powerUp.active) {
      byte pu_color = (powerUp.type == MISSILE) ? COLOR_MISSILE : COLOR_BAIT_BOMB;
      DrawPx(powerUp.x, powerUp.y, pu_color);
  }
  
  // 4. Draw Bait Bomb (Yellow/Red Flash for Explosion)
  if (baitBomb.active) {
      byte bomb_color = COLOR_BAIT_BOMB;
      if (baitBomb.exploded) {
          // Exploded state: Flashing Yellow/Red
          if (baitBomb.timer % 2 == 0) {
              bomb_color = COLOR_BAIT_BOMB; 
          } else {
              bomb_color = COLOR_ZOMBIE; 
          }
      } else {
          // Fuse state: Flashing Yellow/Black
           if (baitBomb.timer < 30) {
              if (baitBomb.timer % 4 != 0) {
                 bomb_color = COLOR_BAIT_BOMB;
              } else {
                 bomb_color = 0; // Black
              }
           }
      }
      DrawPx(baitBomb.x, baitBomb.y, bomb_color);
      
      // Draw 8-Directional Blast + Extended Rays (only during explosion time)
      if (baitBomb.exploded && baitBomb.timer > 0) {
          byte blast_color = (baitBomb.timer % 2 == 0) ? COLOR_BAIT_BOMB : COLOR_ZOMBIE;
          
          // Core 3x3 Blast (already handles diagonals)
          for (int dx = -1; dx <= 1; dx++) {
              for (int dy = -1; dy <= 1; dy++) {
                  if (dx == 0 && dy == 0) continue; 
                  byte ex = baitBomb.x + dx;
                  byte ey = baitBomb.y + dy;
                  
                  if (ex < SCREEN_WIDTH && ex >= 0 && ey < SCREEN_HEIGHT && ey >= 0) {
                      DrawPx(ex, ey, blast_color);
                  }
              }
          }
          
          // Extended Cardinal Rays (2 spaces away)
          if (baitBomb.x + 2 < SCREEN_WIDTH) DrawPx(baitBomb.x + 2, baitBomb.y, blast_color); // East
          if (baitBomb.x - 2 >= 0) DrawPx(baitBomb.x - 2, baitBomb.y, blast_color); // West
          if (baitBomb.y + 2 < SCREEN_HEIGHT) DrawPx(baitBomb.x, baitBomb.y + 2, blast_color); // North
          if (baitBomb.y - 2 >= 0) DrawPx(baitBomb.x, baitBomb.y - 2, blast_color); // South
      }
  }

  // 5. Draw all active zombies (Red).
  for (byte i = 0; i < MAX_ZOMBIES; i++) {
    if (zombies[i].active) {
      DrawPx(zombies[i].x, zombies[i].y, COLOR_ZOMBIE);
    }
  }

  // 6. Draw Dying Zombies with a Flash Effect (Yellow/Red)
  for (byte i = 0; i < MAX_DYING_ZOMBIES; i++) {
      if (dying_zombies[i].active) {
          if (dying_zombies[i].timer % 2 != 0) { 
            DrawPx(dying_zombies[i].x, dying_zombies[i].y, COLOR_HIT); 
          } else {
            DrawPx(dying_zombies[i].x, dying_zombies[i].y, COLOR_ZOMBIE); 
          }
      }
  }
  
  // 7. Draw active missiles (Blue)
  for (byte i = 0; i < MAX_MISSILES; i++) {
      if (missiles[i].active) {
          DrawPx(missiles[i].x, missiles[i].y, COLOR_MISSILE);
      }
  }

  // 8. Draw the Player (White)
  if (player.active) {
    byte player_color = COLOR_PLAYER;
    
    // Death flash logic 
    if (player_hit) {
        if (death_timer_frames < 30) {
            // PHASE 1: Initial HIT (Solid RED for ~30 frames)
            player_color = COLOR_ZOMBIE; 
        } else {
            // PHASE 2: FLASHING (White/Black)
            if (frame_counter % (FLASH_RATE_FRAMES * 2) < FLASH_RATE_FRAMES) {
                player_color = COLOR_HIT; // Yellow/White
            } else {
                player_color = 0;     // Black
            }
        }
    } else {
        // Dash Flash Logic
        if (isDashing) {
             player_color = Green; 
        } 
        // Power-Up Flash Logic (Flash White with held item color)
        else if (current_power_up != NONE) { 
            byte flash_color = (current_power_up == MISSILE) ? COLOR_MISSILE : COLOR_BAIT_BOMB;
            if (frame_counter % (FLASH_RATE_FRAMES * 2) < FLASH_RATE_FRAMES) {
                player_color = flash_color; 
            } else {
                player_color = COLOR_PLAYER; 
            }
        } else {
            player_color = COLOR_PLAYER; 
        }
    }
    
    DrawPx(player.x, player.y, player_color);
  }

  // 9. Draw the Score (Aux LEDs)
  drawScore();

  DisplaySlate(); 
}

// --- VICTORY THEME ---
void playVictoryTheme() {
    Tone_Start(3500, 50); 
    delay(50);
    Tone_Start(4000, 50);
    delay(50);
    Tone_Start(5000, 100); 
    Tone_Start(0, 0); 
}

// ----------------------------------------------------------------------
// 7. HELPER FUNCTION DEFINITIONS
// ----------------------------------------------------------------------

byte countActiveZombies() {
    byte count = 0;
    for (byte i = 0; i < MAX_ZOMBIES; i++) {
        if (zombies[i].active) {
            count++;
        }
    }
    return count;
}

byte findInactiveZombieIndex() {
  for (byte i = 0; i < MAX_ZOMBIES; i++) {
    if (!zombies[i].active) {
      return i;
    }
  }
  return MAX_ZOMBIES; 
}

byte findNearestUnhitZombie(byte start_x, byte start_y, byte hit_mask) {
    int min_dist_sq = 255; 
    byte nearest_index = MAX_ZOMBIES;

    for (byte i = 0; i < MAX_ZOMBIES; i++) {
        if (zombies[i].active && !(hit_mask & (1 << i))) { 
            int dx = zombies[i].x - start_x;
            int dy = zombies[i].y - start_y;
            int dist_sq = dx * dx + dy * dy;

            if (dist_sq < min_dist_sq) {
                min_dist_sq = dist_sq;
                nearest_index = i;
            }
        }
    }
    return nearest_index;
}

// Modified to allow the zombie to move onto the player's square
bool isOccupied(byte check_x, byte check_y, byte moving_zombie_index) {
  // Check against other zombies
  for (byte i = 0; i < MAX_ZOMBIES; i++) {
    if (zombies[i].active && i != moving_zombie_index) {
      if (zombies[i].x == check_x && zombies[i].y == check_y) {
        return true; 
      }
    }
  }
  
  // Check against Pellet (Coin)
  if (pellet.active && pellet.x == check_x && pellet.y == check_y) {
    return true;
  }
  
  // Check against TRANSFORMING SPOTS 
  if (zombie_timer.active && zombie_timer.x == check_x && zombie_timer.y == check_y) {
    return true;
  }
  if (zombie_timer_2.active && zombie_timer_2.x == check_x && zombie_timer_2.y == check_y) { 
    return true;
  }
  if (zombie_timer_3.active && zombie_timer_3.x == check_x && zombie_timer_3.y == check_y) {
    return true;
  }
  
  // Check against Power Up (The collectable item)
  if (powerUp.active && powerUp.x == check_x && powerUp.y == check_y) {
      return true;
  }
  
  // Check against active Bait Bomb (if not exploded)
  if (baitBomb.active && !baitBomb.exploded && baitBomb.x == check_x && baitBomb.y == check_y) {
      return true;
  }
  
  // Check against active Missile
  for (byte i = 0; i < MAX_MISSILES; i++) {
      if (missiles[i].active && missiles[i].x == check_x && missiles[i].y == check_y) {
          return true;
      }
  }
  
  return false;
}

void spawnZombieAt(byte x, byte y) {
    byte new_zombie_index = findInactiveZombieIndex();
    if (new_zombie_index < MAX_ZOMBIES) {
        zombies[new_zombie_index].x = x;
        zombies[new_zombie_index].y = y;
        zombies[new_zombie_index].active = true;
    }
}

void spawnPellet() {
    byte spawn_x, spawn_y;
    
    if (!pellet.active) { 
        for (int i = 0; i < 50; i++) {
            
            spawn_x = random(SCREEN_WIDTH - 2) + 1; 
            spawn_y = random(SCREEN_HEIGHT - 2) + 1; 
            
            if (!isOccupied(spawn_x, spawn_y, MAX_ZOMBIES) && !(player.active && player.x == spawn_x && player.y == spawn_y)) {
                
                pellet.x = spawn_x;
                pellet.y = spawn_y;
                pellet.active = true;
                break;
            }
        }
    }
}

void spawnPowerUp() {
    byte spawn_x, spawn_y;
    
    // Only spawn a power up if the player doesn't already have one
    if (!powerUp.active && current_power_up == NONE) {
        for (int i = 0; i < 50; i++) {
            spawn_x = random(SCREEN_WIDTH);
            spawn_y = random(SCREEN_HEIGHT); 
            
             // Ensure it doesn't spawn on a busy tile or the player
            if (!isOccupied(spawn_x, spawn_y, MAX_ZOMBIES) && !(player.active && player.x == spawn_x && player.y == spawn_y)) { 
                powerUp.x = spawn_x;
                powerUp.y = spawn_y;
                powerUp.active = true;
                
                // FIX: Bias Correction for better "Feeling" of randomness
                PowerUpType next_type;
                
                // 1. Start with a truly random roll (50/50)
                if (random(2) == 0) {
                    next_type = MISSILE; 
                } else {
                    next_type = BAIT_BOMB; 
                }
                
                // 2. Bias Check: If the random roll is the same as the last one,
                //    we force a flip 50% of the time to break streaks.
                if (next_type == last_powerup_spawned) {
                    if (random(2) == 0) {
                        // Flip the choice
                        next_type = (next_type == MISSILE) ? BAIT_BOMB : MISSILE; 
                    }
                }
                
                // Set and track the new power-up type
                powerUp.type = next_type;
                last_powerup_spawned = next_type; 

                break;
            }
        }
    }
}

byte findInactiveDyingZombieIndex() {
    for (byte i = 0; i < MAX_DYING_ZOMBIES; i++) {
        if (!dying_zombies[i].active) {
            return i;
        }
    }
    return MAX_DYING_ZOMBIES;
}

bool isPlayerInCorner() {
    if (player.x == 0 && player.y == SCREEN_HEIGHT - 1) return true;
    if (player.x == 0 && player.y == 0) return true;
    if (player.x == SCREEN_WIDTH - 1 && player.y == SCREEN_HEIGHT - 1) return true;
    if (player.x == SCREEN_WIDTH - 1 && player.y == 0) return true;
    
    return false;
}
