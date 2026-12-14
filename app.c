#include "kernel_cfg.h"
#include "app.h"

#include <stdio.h>
#include <stdbool.h>
#include <spike/hub/display.h>
#include <spike/hub/speaker.h>
#include <spike/hub/system.h>
#include <serial/serial.h>
#include <serial/newlib.h>
#include <syssvc/serial.h>
#include <spike/pup/ultrasonicsensor.h>
#include <spike/pup/forcesensor.h>

#define beep() hub_speaker_play_tone(NOTE_C4, 100)
static const pbio_port_id_t
  sonic_sensor_port    = PBIO_PORT_ID_F,
  force_sensor_port    = PBIO_PORT_ID_D;

/* フォースセンサーを「押した」とみなす力[N](whale-doneのスタート待ちと同じ値) */
#define FORCE_PRESS_N 0.5f

/* 測定モード。フォースセンサーを押すたびに切り替わる */
typedef enum {
  MODE_TRAW,   /* pbioを直接叩いて生の往復エコー時間を読む */
  MODE_DIST,   /* 標準API(DISTL)で距離を読む */
} measure_mode_t;

static void show_mode(measure_mode_t mode) {
  hub_display_char(mode == MODE_TRAW ? 'T' : 'D');
}

/* TRAW[us] -> 距離[mm]。音速343m/s、往復なので÷2、us->sで÷1000、まとめて÷2000 */
#define TRAW_SOUND_NUM 343
#define TRAW_SOUND_DEN 2000
#define TRAW_RAW_MAX   30000  /* これを超えるTRAWは測定範囲外・エコーなし(32767)扱い */

static int32_t traw_to_mm(int32_t raw) {
  if (raw <= 0 || raw > TRAW_RAW_MAX) {
    return -1;
  }
  return (raw * TRAW_SOUND_NUM) / TRAW_SOUND_DEN;
}

/* メインタスク(起動時にのみ関数コールされる) */
void main_task(intptr_t unused) {

  // Connect to BT
  pbio_error_t err = serial_opn_por(SIO_BLUETOOTH_PORTID);
  pup_device_t *sonic = pup_ultrasonic_sensor_get_device(sonic_sensor_port);
  if (err != E_OK) {
    beep();
    hub_display_text_scroll("PAIRING FAILED", 100);
    dly_tsk(5*1000*1000);
    hub_system_shutdown();
  }
  FILE *fp = serial_open_newlib_file(SIO_BLUETOOTH_PORTID);
  if (fp == NULL) {
    beep();
    hub_display_text_scroll("INVALID PORTID", 100);
    dly_tsk(5*1000*1000);
    hub_system_shutdown();
  }
  pup_device_t *force = pup_force_sensor_get_device(force_sensor_port);

  measure_mode_t mode = MODE_TRAW;
  bool was_pressed = false;
  show_mode(mode);

  while (1) {

    /* 押した瞬間(離れている→押されている)だけ切り替える。
       押しっぱなしで切り替わり続けないようにするため。 */
    bool pressed = pup_force_sensor_pressed(force, FORCE_PRESS_N);
    if (pressed && !was_pressed) {
      mode = (mode == MODE_TRAW) ? MODE_DIST : MODE_TRAW;
      show_mode(mode);
      beep();
      fprintf(fp, "--- MODE: %s ---\n", mode == MODE_TRAW ? "TRAW" : "DIST");
    }
    was_pressed = pressed;

    if (mode == MODE_TRAW) {
      /* pbioを直接叩いてTRAW(生の往復エコー時間[us])を読む */
      int32_t traw_us = 0;
      pup_device_get_values(sonic, PBIO_IODEV_MODE_PUP_ULTRASONIC_SENSOR__TRAW, &traw_us);
      int32_t traw_mm = traw_to_mm(traw_us);
      fprintf(fp, "TRAW=%dus(%dmm)\n", traw_us, traw_mm);
    } else {
      int dist = pup_ultrasonic_sensor_distance(sonic);  /* DISTL[mm] */
      fprintf(fp, "DISTL=%dmm\n", dist);
    }

  }

  hub_system_shutdown();

  /* タスク終了 */
  ext_tsk();
}
