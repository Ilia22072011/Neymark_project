#define m2_dir 4
#define m2_speed 5
#define m1_speed 6
#define m1_dir 7
#define sens_l A1
#define sens_r A0

#define dir_l 8
#define dir_r 10

#include <Servo.h>
Servo myservo;  // create Servo object to control a servo

#include <SoftwareSerial.h>

const uint8_t ESP_RX_PIN = A4;
const uint8_t ESP_TX_PIN = A5;

SoftwareSerial espSerial(ESP_RX_PIN, ESP_TX_PIN);

#define COMMAND_BUFFER_SIZE 32 // Задаем размер буфера для приема команд

void sendLine(const char* msg) {
  Serial.println(msg); 
}

char espCommandBuffer[COMMAND_BUFFER_SIZE];
uint8_t espCommandLength = 0;

// Предварительное объявление функции (чтобы компилятор знал о ней заранее)
void processCommand(char* cmd); 

void readCommands(Stream &stream, char *buffer, uint8_t &length) {
  while (stream.available()) {
    const char symbol = stream.read();
    if (symbol == '\n' || symbol == '\r') {
      if (length > 0) {
        buffer[length] = '\0';
        processCommand(buffer);
        length = 0;
      }
    } else if (length < COMMAND_BUFFER_SIZE - 1) {
      buffer[length++] = symbol;
    } else {
      length = 0;
      sendLine("ERR LINE_TOO_LONG");
    }
  }
} // <- Скорее всего, у тебя потерялась именно эта скобка!

void readEspCommands() {
  readCommands(espSerial, espCommandBuffer, espCommandLength);
}


float speed_l = 0.0, speed_r = 0.0, u = 0.0, kP = 0.5, kP_ = 10, last_dist_l = 0.0, last_dist_r = 0.0;
uint32_t last_time_l = 0, last_time_r = 0;
int line_l = 0, line_r = 0, line = 350, cnt_int = 0, speed = 100, max_speed = 500;
bool was_int = false, is_black_r = false, is_black_l = false, is_int = false;


volatile int left_cnt = 0;
volatile int right_cnt = 0;

float base = 128.0;


float get_ang(float right, float left) {
  return (right - left) / base;
}

float rad_to_deg(float ang) {
  return ang * (180 / PI);
}

float get_aver(float right, float left) {
  return (right + left) / 2.0;
}



void left() {
  int dir = digitalRead(dir_l);
  if (dir == 0)
    left_cnt--;
  else
    left_cnt++;
}

void right() {
  int dir = digitalRead(dir_r);
  if (dir == 0)
    right_cnt++;
  else
    right_cnt--;
}

void reset_encoders() {
  noInterrupts();
  left_cnt = 0;
  right_cnt = 0;
  interrupts();
}

float get_dist(int tick) {
  return tick * (PI * 44) / 358;
}

float get_speed_l(float dist) {
  float dL = dist - last_dist_l;
  float dt = millis() - last_time_l;
  last_dist_l = dist;
  last_time_l = millis();
  return (dL / dt) * 1000;
}

float get_speed_r(float dist) {
  float dL = dist - last_dist_r;
  float dt = millis() - last_time_r;
  last_dist_r = dist;
  last_time_r = millis();
  return (dL / dt) * 1000;
}

void read_sens() {
  line_l = analogRead(sens_l);
  line_r = analogRead(sens_r);
  is_black_l = line_l < line;
  is_black_r = line_r < line;
  if (is_black_l && is_black_r) {
    was_int = true;
    is_int = true;
  }
  if (was_int && !is_black_l && !is_black_r) {
    was_int = false;
    is_int = false;
    cnt_int++;
  }
}

void compude_pid() {
  read_sens();
  float err = line_r - line_l;
  u = err * kP;
}

void run_int(int cnt = 1) {
  read_sens();
  cnt_int = 0;
  while (cnt_int < cnt) {
    read_sens();
    compude_pid();
    motor_run(speed - u, speed + u);
    delay(1);
  }
  motor_run(0, 0);
}

void turn(bool left = true) {
  read_sens();
  if (left) {
    motor_run(-speed, speed);
    delay(400);
    while (!is_black_l) {
      read_sens();
      delay(1);
    }
    // while (!is_black_r) {
    //   read_sens();
    //   delay(1);
    // }

  } else {
    motor_run(speed, -speed);
    delay(400);
    while (!is_black_r) {
      read_sens();
      delay(1);
    }
    // while (!is_black_l) {
    //   read_sens();
    //   delay(1);
    // }
  }
  motor_run(0, 0);
}

void motor_run(float speed_l, float speed_r) {
  digitalWrite(m1_dir, (speed_l < 0));
  digitalWrite(m2_dir, (speed_r > 0));
  analogWrite(m1_speed, int(abs(speed_l)));
  analogWrite(m2_speed, int(abs(speed_r)));
}


void drive_straight(float target) {
  float diff = get_dist(left_cnt) - get_dist(right_cnt);
  float base_pwm = target;
  float adjust = diff * kP_;

  adjust = constrain(adjust, -base_pwm, base_pwm);

  motor_run(base_pwm - adjust, base_pwm + adjust);
}

void forward() {
  motor_run(speed, speed);
}

void backward() {
  motor_run(-speed, -speed);
}

void stop_bot() {
  motor_run(0, 0);
}

void to_next_intersection() {
  turn(false);
  run_int(1); 
  motor_run(speed, speed);
  delay(300);
  turn(true);
  delay(100);
  motor_run(-speed, -speed);
  delay(400);
  motor_run(0, 0);
}

void processCommand(char* cmd) {
  // Печатаем пришедшую команду в USB, чтобы видеть её на ПК
  Serial.print("--- ПРИШЛА КОМАНДА: ");
  Serial.println(cmd);

  if (strcmp(cmd, "FWD") == 0) {
    forward();
  } else if (strcmp(cmd, "BWD") == 0) {
    backward();
  } else if (strcmp(cmd, "STOP") == 0) {
    stop_bot();
  } else if (strcmp(cmd, "INT") == 0) {
    run_int(1);
  } else if (strcmp(cmd, "NXT") == 0) {
    to_next_intersection();
  } else if (strcmp(cmd, "TR") == 0) {
    turn(false);
  } else if (strcmp(cmd, "TL") == 0) {
    turn(true);
  }
}




void align() {
  read_sens();
  while (abs(line_l - line_r) > 10) {
    read_sens();
    compude_pid();
    motor_run(-u, u);
    delay(1);
  }
  motor_run(0, 0);
}


void setup() {
  myservo.attach(9);
  for (int i = 4; i < 8; i++) {
    pinMode(i, OUTPUT);
  }
  Serial.begin(9600);
  espSerial.begin(9600);

  pinMode(2, INPUT);
  pinMode(3, INPUT);
  pinMode(8, INPUT);
  pinMode(10, INPUT);

  attachInterrupt(digitalPinToInterrupt(2), left, RISING);
  attachInterrupt(digitalPinToInterrupt(3), right, RISING);

  pinMode(A0, INPUT);
  pinMode(A1, INPUT);

  noInterrupts();
  left_cnt = 0;
  right_cnt = 0;
  interrupts();

}


uint32_t timer = millis();

void loop() {
  Serial.print("RIGHT:");
  Serial.print(get_speed_r(get_dist(right_cnt)));
  Serial.print(" ");
  Serial.print("LEFT:");
  Serial.println(get_speed_l(get_dist(left_cnt)));
  
  read_sens();
  
  // Чтение команд от ESP32
  readEspCommands(); 
  
  delay(1);
}
