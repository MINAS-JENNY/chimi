#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>

// 1. GỌI 7 FILE BIỂU CẢM
#include "normal.h"
#include "nhin_ben_trai.h"
#include "nhin_ben_phai.h"
#include "nhin_xuong.h"
#include "hat_xi.h"
#include "ngap.h"
#include "sleepy.h"
#include "happy.h"

// (Và các file sự kiện khác nếu có như happy, mad...)

TFT_eSPI tft = TFT_eSPI(); 
TFT_eSprite eyes = TFT_eSprite(&tft); 

#define BACKLIGHT_PIN 32 
#define FRAME_WIDTH 320
#define FRAME_HEIGHT 240

// --- ĐỊNH NGHĨA TRẠNG THÁI FSM ---
enum Emotion { 
  NORMAL, 
  NHIN_TRAI, NHIN_PHAI, NHIN_XUONG, // Idle nhóm 1
  HAT_XI, NGAP, SLEEPY,            // Idle nhóm 2 (Nhàm chán)
  HAPPY                            // Trạng thái cảm xúc
};

Emotion currentEmotion = NORMAL; 
Emotion pendingEmotion = NORMAL; // Trạng thái chờ xử lý sau khi diễn xong

int animFrameIdx = 0;            // Chỉ số frame hiện tại của animation
unsigned long animLastMillis = 0; // Thời điểm vẽ frame cuối cùng

// --- BỘ ĐẾM THỜI GIAN ---
unsigned long lastEventTime = 0;       // Lưu thời điểm cuối cùng có người tương tác
unsigned long lastIdleActionTime = 0;  // Lưu thời điểm Pet vừa làm xong một hành động Idle
unsigned long nextIdleWait = 3000;     // Đứng yên chờ ngẫu nhiên từ 2-5s rồi mới Idle tiếp

// Thời gian giới hạn để chuyển sang mode "Nhàm chán" (2 Phút = 120,000 ms)
const unsigned long BOREDOM_THRESHOLD = 120000; 

// --- TẦN SUẤT (FREQUENCY) CỦA NHÓM NHÀM CHÁN ---
// Tổng 3 số này nên là 100 để dễ tính phần trăm (%)
int tyLeNgap = 60;     // 60% ngáp (Nhiều nhất)
int tyLeSleepy = 30;   // 30% mắt díu lại 
int tyLeHatXi = 10;    // 10% hắt xì (Hiếm gặp)

void setup() {
  Serial.begin(115200);
  pinMode(BACKLIGHT_PIN, OUTPUT);
  digitalWrite(BACKLIGHT_PIN, HIGH);

  tft.init();
  tft.setRotation(1); 
  tft.invertDisplay(true); 
  tft.fillScreen(TFT_BLACK); 
  
  eyes.setColorDepth(1); 
  eyes.createSprite(FRAME_WIDTH, FRAME_HEIGHT); 
  eyes.setBitmapColor(TFT_WHITE, TFT_BLACK); 
  
  // Khởi động đồng hồ
  lastEventTime = millis();
  lastIdleActionTime = millis();
  
  // Vẽ khung hình đứng yên đầu tiên (Giả sử bạn lấy frame 0 của mảng normal)
  drawFrame(normal_allArray[0]); 
}

void drawFrame(const unsigned char* frameArray) {
  eyes.fillSprite(0); 
  eyes.drawBitmap(0, 0, frameArray, FRAME_WIDTH, FRAME_HEIGHT, 1, 0);
  eyes.pushSprite(0, 0); 
}

// Hàm chạy animation không chặn (Non-blocking)
// Trả về true nếu đã chạy xong toàn bộ animation
bool runAnimation(const unsigned char* animationArray[], int frameCount, int speed_ms) {
  if (millis() - animLastMillis >= speed_ms) {
    animLastMillis = millis();
    drawFrame(animationArray[animFrameIdx]);
    animFrameIdx++;
    
    if (animFrameIdx >= frameCount) {
      animFrameIdx = 0; // Reset để dùng cho lần sau
      return true;      // Đã xong
    }
  }
  return false; // Đang chạy
}

// Hàm dọn dẹp sau khi phát xong bất kỳ Idle nào để quay về Normal
void resetToNormal() {
  // Nếu có lệnh đang chờ, ưu tiên chuyển sang lệnh đó thay vì về Normal
  if (pendingEmotion != NORMAL) {
    currentEmotion = pendingEmotion;
    pendingEmotion = NORMAL; 
    animLastMillis = 0; // Đảm bảo hành động mới bắt đầu ngay lập tức
  } else {
    currentEmotion = NORMAL;
  }
  
  drawFrame(normal_allArray[0]); // Chốt cứng lại mắt mở
  lastIdleActionTime = millis(); // Reset đồng hồ chờ Idle
  nextIdleWait = random(2000, 5000); // Lần tiếp theo sẽ động đậy sau 2-5 giây
  animFrameIdx = 0; 
}

void listenToSystem() {
  if (Serial.available() > 0) {
    char command = Serial.read();
    
    // Nếu có sự kiện xuất hiện (gõ H để Happy)
    if (command == 'H' || command == 'h') { 
      lastEventTime = millis(); 
      Serial.println("-> Co nguoi! Pet vui ve!");

      // Xóa bộ đệm Serial nếu bạn nhập cả chữ "happy" để không bị lặp lệnh
      while(Serial.available() > 0) Serial.read();

      if (currentEmotion == NORMAL) {
        // Nếu đang rảnh, đổi trạng thái ngay lập tức
        currentEmotion = HAPPY;
        animFrameIdx = 0;      // Reset frame để chạy từ đầu
        animLastMillis = 0;    // Đảm bảo frame đầu tiên được vẽ ngay
      } else {
        // Nếu đang bận diễn, chỉ đưa vào hàng đợi nếu hành động đó quan trọng hơn
        if (pendingEmotion == NORMAL) {
           pendingEmotion = HAPPY;
           Serial.println("-> Dang ban, se Happy sau khi xong!");
        }
      }
    }
  }
}

void loop() {
  listenToSystem(); // Luôn lắng nghe sự kiện để ngắt trạng thái NORMAL

  switch (currentEmotion) {
    
    case NORMAL:
      // Kiểm tra xem đã đứng yên đủ lâu để bắt đầu ngọ nguậy chưa?
      if (millis() - lastIdleActionTime >= nextIdleWait) {
        
        // Kiểm tra xem đã "Ế" khách quá 2 phút chưa?
        if (millis() - lastEventTime >= BOREDOM_THRESHOLD) {
          
          // --- KỊCH BẢN Ế (2 PHÚT) ---
          // Rút thăm ngẫu nhiên từ 1 đến 100
          int randomBoredom = random(1, 101); 
          
          if (randomBoredom <= tyLeNgap) {
             currentEmotion = NGAP;
          } 
          else if (randomBoredom <= tyLeNgap + tyLeSleepy) {
             currentEmotion = SLEEPY;
          } 
          else {
             currentEmotion = HAT_XI;
          }
          
        } else {
          
          // --- KỊCH BẢN BÌNH THƯỜNG (< 2 PHÚT) ---
          // Ngẫu nhiên chọn 1 trong 3 hướng nhìn (tỉ lệ đều nhau 33%)
          int randomLook = random(0, 3);
          if (randomLook == 0) currentEmotion = NHIN_TRAI;
          else if (randomLook == 1) currentEmotion = NHIN_PHAI;
          else currentEmotion = NHIN_XUONG;
        }

        // Reset chỉ số khung hình để animation mới bắt đầu từ đầu
        animFrameIdx = 0;
        animLastMillis = 0; 
      }
      break;

    // --- CÁC TRẠNG THÁI KHÔNG THỂ BỊ NGẮT ---
    case NHIN_TRAI:
      if (runAnimation(nhin_ben_trai_allArray, 5, 20)) {
        resetToNormal();
      }
      break;

    case NHIN_PHAI:
      if (runAnimation(nhin_ben_phai_allArray, 5, 20)) {
        resetToNormal();
      }
      break;

    case NHIN_XUONG:
      if (runAnimation(nhin_xuong_allArray, 5, 20)) {
        resetToNormal();
      }
      break;

    case NGAP:
      if (runAnimation(ngap_allArray, 10, 25)) {
        resetToNormal();
      }
      break;

    case SLEEPY:
      if (runAnimation(sleepy_allArray, 15, 30)) {
        resetToNormal();
      }
      break;

    case HAT_XI:
      if (runAnimation(hat_xi_allArray, 7, 10)) {
        resetToNormal();
      }
      break;

    // --- SỰ KIỆN TƯƠNG TÁC ---
    case HAPPY:
      if (runAnimation(happy_allArray, 5, 15)) {
        resetToNormal();
      }
      break;
  }
}