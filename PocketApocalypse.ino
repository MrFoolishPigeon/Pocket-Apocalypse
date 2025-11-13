// ----------------------------------------------------------------------
// Meggy Jr. Zombie Apocalypse (V113 - V107 Revert with 1000ms Tone)
// Fixes: 
// 1. Reverts to V107 logic.
// 2. Implements simple, blocking 1500Hz tone for 1000ms (1 second) on player hit.
// ----------------------------------------------------------------------

#include <MeggyJrSimple.h> 

const byte SCREEN_WIDTH = 8;
const byte SCREEN_HEIGHT = 8;

// COLOR SCHEME:
const byte COLOR_PLAYER = White;   
const byte COLOR_ZOMBIE = Red;     
const byte COLOR_HIT = Yellow;     
const byte COLOR_PELLET = Orange;  
const byte COLOR_POWERUP = Blue;   
const byte COLOR_MISSILE = Blue;   
const byte COLOR_VICTORY = Green; 

// GAME CONSTANTS
const int ZOMBIE_MOVE_DELAY = 30; 
const int ZOMBIE_SPEED_MODIFIER = 1.85; 
const int DEATH_RESET_FRAMES = 100; 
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
const byte MAX_PELLETS_TO_WIN = 9; 
const byte MISSILE_MAX_POSSIBLE_HITS = 5; 
const int VICTORY_FLASH_FRAMES = 150; 
const int VICTORY_MIN_DISPLAY_FRAMES = 200; 
const byte SCORE_TEST_CYCLE_LENGTH = 3; 
const long MOVE_INTERVAL_MS = 100; 

// ----------------------------------------------------------------------
// 2. DATA STRUCTURES
// ----------------------------------------------------------------------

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
};

struct DyingZombie {
    byte x;
    byte y;
    int timer; 
    bool active;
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
bool hasMissile = false;
bool score_led_flashing = false; 
int score_flash_timer = 0;
const byte SCORE_LEDS_MASK = 0b00000111; 

// Variables for debouncing (Only A and B need debouncing now)
bool prev_Button_B = false;                       
bool prev_Button_A = false; 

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
    // --- WIN CONDITION OR DEATH RESET ---
    
    if (win_condition_met) {
        death_timer_frames++; 
        
        // VICTORY DEADZONE LOGIC: Only allow reset after minimum time (200 frames)
        if (death_timer_frames >= VICTORY_MIN_DISPLAY_FRAMES) {
             if (Button_A || Button_B || Button_Up || Button_Down || Button_Left || Button_Right) {
                 resetGame();
             }
        }
    } else {
        // Death reset
        death_timer_frames++;

        if (death_timer_frames >= DEATH_RESET_FRAMES) {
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
  hasMissile = false;
  isDashing = false;
  player_target_x = player.x; 
  player_target_y = player.y;
  score_led_flashing = false;
  score_flash_timer = 0;
  last_move_time = 0; 

  for (byte i = 0; i < MAX_ZOMBIES; i++) { zombies[i].active = false; }
  for (byte i = 0; i < MAX_MISSILES; i++) { missiles[i].active = false; }
  for (byte i = 0; i < MAX_DYING_ZOMBIES; i++) { dying_zombies[i].active = false; }
  
  pellet.active = false; 
  zombie_timer.active = false; 
  zombie_timer_2.active = false; 
  zombie_timer_3.active = false; 
  powerUp.active = false;

  spawnPellet(); 

  spawn_timer_frames = 0;
  frame_counter = 0;
  death_timer_frames = 0;   
  
  // Explicitly stop any lingering tone
  Tone_Start(0, 0);          
}

// --- PLAYER INPUT (Dash and Missile only) ---
void handleInput() {
  
  // Debounce A and B buttons
  bool b_pressed = Button_B && !prev_Button_B; 
  bool a_pressed = Button_A && !prev_Button_A; 

  prev_Button_A = Button_A;
  prev_Button_B = Button_B;
  
  if (player_hit || win_condition_met) {
    return; 
  }

  // CRITICAL: Ensure player is at their target before a new action can begin
  if (player.x == player_target_x && player.y == player_target_y) { 
    isDashing = false; 
  }
  
  // 1. CORNER DASH LOGIC (Priority 1: A Button)
  if (!isDashing && a_pressed && isPlayerInCorner()) { 
      // Dash targets logic remains the same
      if (player.x == 0 && player.y == 0) { player_target_x = SCREEN_WIDTH - 1; player_target_y = SCREEN_HEIGHT - 1; }
      else if (player.x == 0 && player.y == SCREEN_HEIGHT - 1) { player_target_x = SCREEN_WIDTH - 1; player_target_y = 0; } 
      else if (player.x == SCREEN_WIDTH - 1 && player.y == SCREEN_HEIGHT - 1) { player_target_x = 0; player_target_y = 0; }
      else if (player.x == SCREEN_WIDTH - 1 && player.y == 0) { player_target_x = 0; player_target_y = SCREEN_HEIGHT - 1; }

      isDashing = true; 
      Tone_Start(3000, 20); 
      last_move_time = millis(); // Don't delay dash
      return; 
  }

  // 2. Missile Fire Logic (Priority 2: B Button, if not in corner)
  if (b_pressed && !isDashing) {
      if (hasMissile) {
          byte missile_index = 0;
          if (!missiles[missile_index].active) {
              
              missiles[missile_index].x = player.x;
              missiles[missile_index].y = player.y;
              missiles[missile_index].active = true;
              missiles[missile_index].returning = false;
              missiles[missile_index].hit_zombie_mask = 0;
              missiles[missile_index].hit_count = 0; 
              
              // Calculate the dynamic hit limit: Half Rounded Up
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
              hasMissile = false; 
              Tone_Start(2000, 50); 
          }
      }
  }
}

// --- PLAYER CONTINUOUS MOVEMENT ---
void movePlayerContinuous() {
    
    // Check if the required time interval has passed
    if (millis() - last_move_time < MOVE_INTERVAL_MS) {
        return; 
    }
    
    // Only allow movement if not dashing
    if (!isDashing) {
        int dx = 0; 
        int dy = 0;
        bool move_made = false;
        
        // Check for directional input (uses raw button state)
        if (Button_Up) { dy = 1; move_made = true; } 
        else if (Button_Down) { dy = -1; move_made = true; }
      
        if (!move_made) {
          if (Button_Left) { dx = -1; move_made = true; } 
          else if (Button_Right) { dx = 1; move_made = true; }
        }
        
        if (move_made) {
          byte new_player_x = player.x + dx;
          byte new_player_y = player.y + dy;
          
          // Check boundaries and apply movement
          if (new_player_x < SCREEN_WIDTH && new_player_x >= 0) { player.x = new_player_x; }
          if (new_player_y < SCREEN_HEIGHT && new_player_y >= 0) { player.y = new_player_y; }
  
          // Reset the timer based on the system clock
          last_move_time = millis(); 
        }
    }
}

// --- PLAYER DASH MOVEMENT ---
void movePlayerDash() {
    if (isDashing) {
        // Check if target reached
        if (player.x == player_target_x && player.y == player_target_y) {
            isDashing = false; 
            Tone_Start(5000, 10); 
            return;
        }

        // Calculate steps towards target
        int dx = player_target_x - player.x;
        int dy = player_target_y - player.y;
        
        // Move diagonally 
        if (dx != 0) { player.x += (dx > 0) ? 1 : -1; } 
        if (dy != 0) { player.y += (dy > 0) ? 1 : -1; }
    }
}

// --- ZOMBIE AI MOVEMENT (SCORE-BASED SPEED) ---
void moveZombies() {
  // Calculate movement delay based on the player's SCORE
  int current_move_delay = ZOMBIE_MOVE_DELAY - (total_pellets_collected * ZOMBIE_SPEED_MODIFIER);
  
  // Ensure the delay never goes below 1 (for fastest speed)
  if (current_move_delay < 1) {
    current_move_delay = 1; 
  }

  for (byte i = 0; i < MAX_ZOMBIES; i++) {
    if (zombies[i].active && frame_counter % current_move_delay == 0) {
      
      byte target_x = zombies[i].x; 
      byte target_y = zombies[i].y;
      
      int desired_dx = 0;
      int desired_dy = 0;
      
      // --- AI PRIORITY ---
      
      if (random(10) == 0) { 
        // 1. RANDOM MOVEMENT (10% chance)
        byte rand_move = random(4); 
        if (rand_move == 0 && target_x > 0) desired_dx = -1;
        else if (rand_move == 1 && target_x < SCREEN_WIDTH - 1) desired_dx = 1;
        else if (rand_move == 2 && target_y < SCREEN_HEIGHT - 1) desired_dy = 1;
        else if (rand_move == 3 && target_y > 0) desired_dy = -1;
        
      } else {
        // 2. CHASE PLAYER (90% chance, Default)
        if (zombies[i].x < player.x) desired_dx = 1; 
        else if (zombies[i].x > player.x) desired_dx = -1;
        
        if (zombies[i].y < player.y) desired_dy = 1; 
        else if (zombies[i].y > player.y) desired_dy = -1;
      }
      
      // Calculate potential new coordinates
      target_x = zombies[i].x + desired_dx;
      target_y = zombies[i].y + desired_dy;

      // --- BOUNDARY AND COLLISION CHECKS ---
      
      // Boundary check
      if (target_x >= SCREEN_WIDTH || target_x < 0) target_x = zombies[i].x;
      if (target_y >= SCREEN_HEIGHT || target_y < 0) target_y = zombies[i].y;

      // Move logic (only if the spot is not occupied)
      bool moved_x = false;
      // Zombie is NOT blocked by player. It can move onto the player's square.
      if (zombies[i].x != target_x && !isOccupied(target_x, zombies[i].y, i)) {
        zombies[i].x = target_x; 
        moved_x = true;
      } else {
        target_x = zombies[i].x; // If X failed, reset target X for Y check
      }

      // Zombie is NOT blocked by player. It can move onto the player's square.
      if (zombies[i].y != target_y && !isOccupied(zombies[i].x, target_y, i)) {
        zombies[i].y = target_y; 
      } else if (!moved_x && desired_dx != 0 && desired_dy != 0) {
          // If Y failed and we attempted a diagonal, try X again if it wasn't blocked
          if (target_x != zombies[i].x && !isOccupied(target_x, zombies[i].y, i)) {
              zombies[i].x = target_x; 
          }
      }
    }
  }
}

// --- MISSILE LOGIC ---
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
                    // ** DYNAMIC HIT LIMIT CHECK **
                    if (missiles[i].hit_count < missiles[i].hit_limit) { 
                        
                        byte hit_index = missiles[i].target_zombie_index;
                        if (hit_index < MAX_ZOMBIES) {
                            
                            // Start the Death Flash Animation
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
    // TIMER 1 
    if (zombie_timer.active) {
        zombie_timer.timer--;
        if (zombie_timer.timer <= 0) {
            zombie_timer.active = false;
            spawnZombieAt(zombie_timer.x, zombie_timer.y); 
        }
    }

    // TIMER 2 
    if (zombie_timer_2.active) {
        zombie_timer_2.timer--;
        if (zombie_timer_2.timer <= 0) {
            zombie_timer_2.active = false;
            spawnZombieAt(zombie_timer_2.x, zombie_timer_2.y); 
        }
    }
    
    // TIMER 3
    if (zombie_timer_3.active) {
        zombie_timer_3.timer--;
        if (zombie_timer_3.timer <= 0) {
            zombie_timer_3.active = false;
            spawnZombieAt(zombie_timer_3.x, zombie_timer_3.y); 
        }
    }
}

// --- COLLISION CHECK (Pellet and Power Up) ---
void checkPelletPowerUpCollision() {
  
  // Prevent collection while dashing
  if (isDashing) {
      return; 
  }
  
  // 1. Player vs. Power Up Check (Collected - Blue Missile)
  if (powerUp.active && player.active) {
      if (player.x == powerUp.x && player.y == powerUp.y) {
          powerUp.active = false;
          hasMissile = true; 
      }
  }

  // 2. Player vs. Pellet Check (Collected - Orange Regular Pellet)
  if (pellet.active && player.active) {
    if (player.x == pellet.x && player.y == pellet.y) {
        
        // Regular Pellet Collect Tone
        Tone_Start(1000, 50); 

        byte collected_x = pellet.x;
        byte collected_y = pellet.y;
        
        // 1. Clear the old pellet location and 2. spawn a new one
        pellet.active = false;
        spawnPellet(); 

        // 3. Assign the transformation job to an available timer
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
        else {
            // All three timers are busy.
        }
        
        // --- SCORE TRACKING ---
        total_pellets_collected++; 
        
        // --- SCOREBOARD CYCLE LOGIC (D0-D2) ---
        // Increment streak (0, 1, 2)
        current_pellet_streak++;
        if (current_pellet_streak >= SCORE_TEST_CYCLE_LENGTH) {
            // Start the visual flash
            score_led_flashing = true;
            score_flash_timer = 20; // Flash for 20 frames (400ms)
            current_pellet_streak = 0; // Reset the cycle
        }
        
        // --- POWER-UP RESPAWN FIX ---
        // Spawn PowerUp only after every POWERUP_THRESHOLD (3) pellets have been collected.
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
    // Player vs. Zombie Check (Direct Contact)
    for (byte i = 0; i < MAX_ZOMBIES; i++) {
        if (zombies[i].active && player.active) {
            if (zombies[i].x == player.x && zombies[i].y == player.y) {
                player_hit = true; 
                
                // ** FIX: Play 1500 Hz tone for 1000ms (1 second) **
                // This is a blocking tone that uses delay() to ensure the full duration is heard.
                Tone_Start(1500, 1000); 
                delay(1000); // Wait for the tone to complete
                Tone_Start(0, 0); // Explicitly stop the tone

                return; 
            }
        }
    }
}


// --- DRAWING ---

void drawScore() {
    // D0-D2 Cycle Test Mode
    byte score_mask = 0;
    
    // 1. Handle Flash Phase
    if (score_led_flashing) {
        // Flash D0, D1, D2
        if (frame_counter % 2 == 0) {
            score_mask = SCORE_LEDS_MASK; // D0, D1, D2 ON
        } else {
            score_mask = 0; // All 8 OFF (since 0b00000000)
        }
    } else {
        // 2. Handle Normal Cycle Phase (0, 1, or 2)
        // current_pellet_streak is 0, 1, or 2.
        
        // The mask is (1 << N) - 1, where N is the streak length.
        score_mask = (1 << current_pellet_streak) - 1; 
    }
    
    SetAuxLEDs(score_mask); 
}

void drawGame() {
  // If the game is won, display the victory screen
  if (win_condition_met) {
      ClearSlate();
      
      // 1. Handle Flashing Phase (0 to VICTORY_FLASH_FRAMES (150))
      if (death_timer_frames < VICTORY_FLASH_FRAMES) { 
          // Use the SLOWER VICTORY_FLASH_RATE
          if (frame_counter % (VICTORY_FLASH_RATE * 2) < VICTORY_FLASH_RATE) { 
              // Flashing Green
              for (byte x = 0; x < SCREEN_WIDTH; x++) {
                  for (byte y = 0; y < SCREEN_HEIGHT; y++) {
                      DrawPx(x, y, COLOR_VICTORY); 
                  }
              }
          } else {
              // Black/empty 
          }
      } else {
          // 2. Handle Solid Screen with Smiley Face Phase (After flashing)
          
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
  
  // 1. Draw Power Pellet (Orange) - the one to be collected
  if (pellet.active) {
      DrawPx(pellet.x, pellet.y, COLOR_PELLET);
  }

  // 2. Draw TRANSFORMING Pellets (Orange/Red Flash)
  auto draw_transforming_pellet = [](PelletZombieTimer& timer) {
      if (timer.active) {
          byte pellet_color = COLOR_PELLET;

          // Flash Red and Orange
          if (frame_counter % (TRANSFORM_FLASH_RATE * 2) < TRANSFORM_FLASH_RATE) {
              pellet_color = COLOR_ZOMBIE; // Red flash
          } else {
              pellet_color = COLOR_PELLET; // Orange base color
          }
          
          DrawPx(timer.x, timer.y, pellet_color);
      }
  };

  draw_transforming_pellet(zombie_timer);
  draw_transforming_pellet(zombie_timer_2); 
  draw_transforming_pellet(zombie_timer_3); 

  // 3. Draw Power Up (Blue)
  if (powerUp.active) {
      DrawPx(powerUp.x, powerUp.y, COLOR_POWERUP);
  }

  // 4. Draw all active zombies (Red).
  for (byte i = 0; i < MAX_ZOMBIES; i++) {
    if (zombies[i].active) {
      DrawPx(zombies[i].x, zombies[i].y, COLOR_ZOMBIE);
    }
  }

  // 5. Draw Dying Zombies with a Flash Effect (Yellow/Red)
  for (byte i = 0; i < MAX_DYING_ZOMBIES; i++) {
      if (dying_zombies[i].active) {
          // Flash Yellow and Red/Blank quickly (uses the FAST FLASH_RATE_FRAMES)
          if (dying_zombies[i].timer % 2 != 0) { 
            DrawPx(dying_zombies[i].x, dying_zombies[i].y, COLOR_HIT); 
          } else {
            DrawPx(dying_zombies[i].x, dying_zombies[i].y, COLOR_ZOMBIE); 
          }
      }
  }
  
  // 6. Draw active missiles (Blue)
  for (byte i = 0; i < MAX_MISSILES; i++) {
      if (missiles[i].active) {
          DrawPx(missiles[i].x, missiles[i].y, COLOR_MISSILE);
      }
  }

  // 7. Draw the Player (White)
  if (player.active) {
    byte player_color = COLOR_PLAYER;
    
    // Death flash logic 
    if (player_hit) {
        // Player flashes between Yellow (COLOR_HIT) and Black (0)
        if (frame_counter % (FLASH_RATE_FRAMES * 2) < FLASH_RATE_FRAMES) {
            player_color = COLOR_HIT; // Yellow death flash
        } else {
            player_color = 0;     // Black (off)
        }
    } else {
        // Dash Flash Logic
        if (isDashing) {
             player_color = Green; 
        } 
        // Power-Up Flash Logic (Flash Blue and White)
        else if (hasMissile) {
            if (frame_counter % (FLASH_RATE_FRAMES * 2) < FLASH_RATE_FRAMES) {
                player_color = COLOR_POWERUP; // Blue
            } else {
                player_color = COLOR_PLAYER; // White
            }
        } else {
            player_color = COLOR_PLAYER; // White
        }
    }
    
    DrawPx(player.x, player.y, player_color);
  }

  // 8. Draw the Score (Aux LEDs)
  drawScore();

  DisplaySlate(); 
}

// --- VICTORY THEME (Sound restored from V104) ---
void playVictoryTheme() {
    // VICTORY TONE SEQUENCE
    Tone_Start(3500, 50); 
    delay(50);
    Tone_Start(4000, 50);
    delay(50);
    Tone_Start(5000, 100); 
    // Stop tone after sequence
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
        return true; // Blocked by another zombie
      }
    }
  }
  
  // NOTE: The player is deliberately NOT checked here, allowing the zombie to move onto the player's position.
  
  // Check against Pellet (the new pellet)
  if (pellet.active && pellet.x == check_x && pellet.y == check_y) {
    return true;
  }
  // Check against TRANSFORMING SPOTS (Timer 1, 2, and 3)
  if (zombie_timer.active && zombie_timer.x == check_x && zombie_timer.y == check_y) {
    return true;
  }
  if (zombie_timer_2.active && zombie_timer_2.x == check_x && zombie_timer_2.y == check_y) { 
    return true;
  }
  if (zombie_timer_3.active && zombie_timer_3.x == check_x && zombie_timer_3.y == check_y) {
    return true;
  }
  // Check against Power Up (Missile)
  if (powerUp.active && powerUp.x == check_x && powerUp.y == check_y) {
      return true;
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
    bool placed = false;
    
    // Check if a pellet is already active (the newly spawned one)
    if (!pellet.active) { 
        for (int i = 0; i < 50; i++) {
            
            // Restrict to inner 6x6 area (x=1 to 6, y=1 to 6)
            spawn_x = random(SCREEN_WIDTH - 2) + 1; 
            spawn_y = random(SCREEN_HEIGHT - 2) + 1; 
            
            // Check occupancy against ALL entities, including the transformation spots and player
            if (!isOccupied(spawn_x, spawn_y, MAX_ZOMBIES) && !(player.active && player.x == spawn_x && player.y == spawn_y)) {
                
                pellet.x = spawn_x;
                pellet.y = spawn_y;
                pellet.active = true;
                placed = true;
                break;
            }
        }
    }
}

void spawnPowerUp() {
    byte spawn_x, spawn_y;
    bool placed = false;
    
    if (!powerUp.active) {
        for (int i = 0; i < 50; i++) {
            spawn_x = random(SCREEN_WIDTH);
            spawn_y = random(SCREEN_HEIGHT); 
            
             // Check occupancy against ALL entities and player
            if (!isOccupied(spawn_x, spawn_y, MAX_ZOMBIES) && !(player.active && player.x == spawn_x && player.y == spawn_y)) { 
                powerUp.x = spawn_x;
                powerUp.y = spawn_y;
                powerUp.active = true;
                placed = true;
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
    // Check Top-Left Corner (0, 7)
    if (player.x == 0 && player.y == SCREEN_HEIGHT - 1) return true;
    
    // Check Bottom-Left Corner (0, 0)
    if (player.x == 0 && player.y == 0) return true;
    
    // Check Top-Right Corner (7, 7)
    if (player.x == SCREEN_WIDTH - 1 && player.y == SCREEN_HEIGHT - 1) return true;
    
    // Check Bottom-Right Corner (7, 0)
    if (player.x == SCREEN_WIDTH - 1 && player.y == 0) return true;
    
    return false;
}
