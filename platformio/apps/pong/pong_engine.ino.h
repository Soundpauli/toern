// PONG owns its ball, collision policy, note retriggers and rainbow tail.
static bool pongBallInitialized = false;
static int pongBallX = 1;
static int pongBallY = 1;
static int pongVelocityX = 1;
static int pongVelocityY = 1;
static unsigned long pongLastUpdate = 0;
static uint16_t pongUpdateInterval __attribute__((aligned(4))) = 70;

// Comet tail tracking (using int8_t to save RAM)
static const int8_t pongTailLength = 4;
DMAMEM int8_t pongTailX[pongTailLength] __attribute__((aligned(4)));
DMAMEM int8_t pongTailY[pongTailLength] __attribute__((aligned(4)));
DMAMEM int8_t pongTailIndex = 0;
DMAMEM uint8_t pongCollisionCount = 0;

FLASHMEM static void adjustPongAngle(int &vx, int &vy) {
  int signX = (vx >= 0) ? 1 : -1;
  int signY = (vy >= 0) ? 1 : -1;
  int absVx = abs(vx);
  int absVy = abs(vy);

  int currentIdx;
  if (absVx == 1 && absVy == 1) {
    currentIdx = 0;
  } else if (absVx == 2 && absVy == 1) {
    currentIdx = 1;
  } else {
    currentIdx = 2;  // absVx == 1 && absVy == 2
  }

  int newIdx = currentIdx;
  for (int attempts = 0; attempts < 4 && newIdx == currentIdx; attempts++) {
    newIdx = random(0, 3);
  }

  int newAbsVx = 1;
  int newAbsVy = 1;
  switch (newIdx) {
    case 0: newAbsVx = 1; newAbsVy = 1; break;
    case 1: newAbsVx = 2; newAbsVy = 1; break;
    case 2: newAbsVx = 1; newAbsVy = 2; break;
  }

  vx = signX * newAbsVx;
  vy = signY * newAbsVy;
}

 FLASHMEM static void registerPongCollision(int &vx, int &vy) {
  pongCollisionCount++;
  if (pongCollisionCount >= 10) {
    pongCollisionCount = 0;
    adjustPongAngle(vx, vy);
  }
}

FLASHMEM static void resetPongGame() {
  pongBallInitialized = false;
  // Clear tail history
  for (int i = 0; i < pongTailLength; i++) {
    pongTailX[i] = -1;
    pongTailY[i] = -1;
  }
  pongTailIndex = 0;
  pongCollisionCount = 0;
}

FLASHMEM static void initPongBall() {
  // Spawn at random position
  pongBallX = random(1, appMatrixWidth() + 1);
  pongBallY = random(1, appMatrixHeight() + 1);

  // Random angle between 25-65° to avoid perfect 45°
  int angle = random(25, 66);
  bool flipX = (random(0, 2) == 0);
  bool flipY = (random(0, 2) == 0);

  // Simple angle-to-velocity mapping without floats:
  // angle 30°→vx=2,vy=1  45°→vx=1,vy=1  60°→vx=1,vy=2
  if (angle < 40) {
    pongVelocityX = 2;
    pongVelocityY = 1;
  } else if (angle > 50) {
    pongVelocityX = 1;
    pongVelocityY = 2;
  } else {
    pongVelocityX = 1;
    pongVelocityY = 1;
  }

  if (flipX) pongVelocityX = -pongVelocityX;
  if (flipY) pongVelocityY = -pongVelocityY;

  pongLastUpdate = millis();
  pongBallInitialized = true;
}

static bool pongNoteAt(int px, int py) {
  if (px < 1 || px > (int)appMatrixWidth() || py < 1 || py > appMatrixHeight()) {
    return false;
  }

  unsigned int pageIndex = (appPattern().edit > 0) ? (appPattern().edit - 1) : 0;
  unsigned int globalX = (pageIndex * appMatrixWidth()) + px;
  if (globalX > APP_PATTERN_STEPS) {
    return false;
  }

  int channel = appPattern().grid[globalX][py].channel;
  if (channel == 0) return false;
  if (appVoiceDisabled(channel)) return false;

  // Pong only interacts with muted voices so unmuted playback stays untouched.
  if (!appVoiceMuted(channel)) return false;

  return true;
}

static void triggerPongCollision(int px, int py) {
  if (px < 1 || px > (int)appMatrixWidth() || py < 1 || py > appMatrixHeight()) {
    return;
  }

  unsigned int pageIndex = (appPattern().edit > 0) ? (appPattern().edit - 1) : 0;
  unsigned int globalX = (pageIndex * appMatrixWidth()) + px;
  if (globalX > APP_PATTERN_STEPS) {
    return;
  }

  // Force-play muted cells; unmuted cells are filtered out in pongNoteAt().
  appTriggerGridNote(globalX, py, true);
}

FLASHMEM static void updatePongBall() {
  if (!pongBallInitialized) {
    initPongBall();
  }

  unsigned long now = millis();
  if (now - pongLastUpdate < pongUpdateInterval) {
    return;
  }
  pongLastUpdate = now;

  int vx = pongVelocityX;
  int vy = pongVelocityY;

  int nextX = pongBallX + vx;
  int nextY = pongBallY + vy;

  if (nextX < 1 || nextX > (int)appMatrixWidth()) {
    vx = -vx;
    nextX = pongBallX + vx;
  }

  if (nextY < 1 || nextY > appMatrixHeight()) {
    vy = -vy;
    nextY = pongBallY + vy;
  }

  bool axisCollision = false;

  // Check X-axis collisions (check ALL cells along the path)
  if (vx != 0) {
    int stepX = (vx > 0) ? 1 : -1;
    for (int step = 1; step <= abs(vx); step++) {
      int checkX = pongBallX + (step * stepX);
      if (checkX >= 1 && checkX <= (int)appMatrixWidth() && pongNoteAt(checkX, pongBallY)) {
        triggerPongCollision(checkX, pongBallY);
        vx = -vx;
        axisCollision = true;
        registerPongCollision(vx, vy);
        break;
      }
    }
  }

  // Check Y-axis collisions (check ALL cells along the path)
  if (vy != 0 && !axisCollision) {
    int stepY = (vy > 0) ? 1 : -1;
    for (int step = 1; step <= abs(vy); step++) {
      int checkY = pongBallY + (step * stepY);
      if (checkY >= 1 && checkY <= appMatrixHeight() && pongNoteAt(pongBallX, checkY)) {
        triggerPongCollision(pongBallX, checkY);
        vy = -vy;
        axisCollision = true;
        registerPongCollision(vx, vy);
        break;
      }
    }
  }

  // Check diagonal collision only if no axis collision
  if (!axisCollision) {
    int collisionX = pongBallX + vx;
    int collisionY = pongBallY + vy;
    if (collisionX >= 1 && collisionX <= (int)appMatrixWidth() && collisionY >= 1 && collisionY <= appMatrixHeight() && pongNoteAt(collisionX, collisionY)) {
      triggerPongCollision(collisionX, collisionY);
      vx = -vx;
      vy = -vy;
      registerPongCollision(vx, vy);
    }
  }

  // Store old position in tail before moving
  pongTailX[pongTailIndex] = pongBallX;
  pongTailY[pongTailIndex] = pongBallY;
  pongTailIndex = (pongTailIndex + 1) % pongTailLength;

  pongBallX = constrain(pongBallX + vx, 1, (int)appMatrixWidth());
  pongBallY = constrain(pongBallY + vy, 1, appMatrixHeight());

  pongVelocityX = vx;
  pongVelocityY = vy;
}

FLASHMEM static void drawPongBall() {
  // Draw colorful fading tail (oldest to newest)
  for (int i = 0; i < pongTailLength; i++) {
    int tailIdx = (pongTailIndex + i) % pongTailLength;
    int tx = pongTailX[tailIdx];
    int ty = pongTailY[tailIdx];

    // Skip invalid positions
    if (tx < 1 || ty < 1) continue;

    // Calculate fade (oldest = dimmest, newest = brightest)
    int brightness = (i + 1) * 255 / (pongTailLength + 1);

    // Create rainbow effect: cycle through hue based on position in tail
    uint8_t hue = (i * 255 / pongTailLength);
    CRGB color = CHSV(hue, 255, brightness);

    appSetPixel(tx, ty, color);
  }

  // Draw bright white ball at current position
  appSetPixel(pongBallX, pongBallY, CRGB(255, 255, 255));
}
