#ifndef MARIO_MUSIC_H
#define MARIO_MUSIC_H

#include <Arduino.h>

// Частоты нот
#define NOTE_E4  330
#define NOTE_G4  392
#define NOTE_A4  440
#define NOTE_AS4 466
#define NOTE_B4  494
#define NOTE_C5  523
#define NOTE_D5  587
#define NOTE_E5  659
#define NOTE_F5  698
#define NOTE_G5  784
#define NOTE_A5  880

// Функция генерации звука
void singMotor(int freq, int duration_ms) {
  if (freq == 0) {
    delay(duration_ms);
    return;
  }
  
  long period = 1000000L / freq;
  long half_period = period / 2;
  long cycles = ((long)freq * duration_ms) / 1000;

  digitalWrite(m1_dir, LOW);
  digitalWrite(m2_dir, LOW);

  for (long i = 0; i < cycles; i++) {
    digitalWrite(m1_speed, HIGH);
    digitalWrite(m2_speed, HIGH);
    delayMicroseconds(half_period);
    digitalWrite(m1_speed, LOW);
    digitalWrite(m2_speed, LOW);
    delayMicroseconds(half_period);
  }
}

// Полная мелодия Марио
void playMario() {
  // Останавливаем моторы напрямую
  analogWrite(m1_speed, 0);
  analogWrite(m2_speed, 0);
  delay(200);

  int melody[] = {
    // Вступление
    NOTE_E5, NOTE_E5, 0, NOTE_E5, 0, NOTE_C5, NOTE_E5, 0, NOTE_G5, 0, NOTE_G4, 0,
    // Куплет (Часть 1)
    NOTE_C5, 0, NOTE_G4, 0, NOTE_E4, 0, NOTE_A4, 0, NOTE_B4, 0, NOTE_AS4, NOTE_A4, 0,
    // Куплет (Часть 2)
    NOTE_G4, NOTE_E5, NOTE_G5, NOTE_A5, 0, NOTE_F5, NOTE_G5, 0, NOTE_E5, 0, NOTE_C5, NOTE_D5, NOTE_B4, 0
  };
  
  int durations[] = {
    150, 150, 150, 150, 150, 150, 150, 150, 150, 450, 150, 450,
    150, 300, 150, 300, 150, 300, 150, 150, 150, 150, 150, 150, 150,
    200, 200, 200, 150, 150, 150, 150, 150, 150, 150, 150, 150, 150, 450
  };

  int length = sizeof(melody) / sizeof(melody[0]);

  for (int i = 0; i < length; i++) {
    singMotor(melody[i], durations[i]);
    delay(20);
  }
}

#endif