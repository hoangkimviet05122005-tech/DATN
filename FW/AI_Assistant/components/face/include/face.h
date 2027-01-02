#pragma once
void face_init(void);
void robot_status(const char *text);
void robot_talk_start(void);
void robot_talk_stop(void);
void robot_listen_start(void);
void robot_listen_stop(void);
void robot_happy(void);
void face_task(void *arg);
