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

/* 表示する測定方式。フォースセンサーを押すたびに切り替わる */
typedef enum {
  MODE_DIST,  /* 標準API(DISTL)の距離[mm] */
  MODE_TRAW,  /* pbio直読みの生の往復エコー時間[us] */
} measure_mode_t;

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

  measure_mode_t mode = MODE_DIST;
  bool was_touched = false;
  hub_display_char('D');

  while (1) {

    /* フォースセンサーが押された瞬間(離→押の変化)だけモードを切り替える。
       押しっぱなしで何度も切り替わらないよう、前回の状態と比べる。 */
    bool touched = pup_force_sensor_touched(force);
    if (touched && !was_touched) {
      mode = (mode == MODE_DIST) ? MODE_TRAW : MODE_DIST;
      hub_display_char(mode == MODE_DIST ? 'D' : 'T');
      beep();
    }
    was_touched = touched;

    if (mode == MODE_DIST) {
      int dist = pup_ultrasonic_sensor_distance(sonic);  /* DISTL[mm] */
      fprintf(fp, "DISTL=%dmm\n", dist);
    } else {
      /* pbioを直接叩いてTRAW(生の往復エコー時間[us])を読む。
         モードを切り替えた直後の1回だけセンサーのモード切替(約50ms)が入る。 */
      int32_t traw_us = 0;
      pup_device_get_values(sonic, PBIO_IODEV_MODE_PUP_ULTRASONIC_SENSOR__TRAW, &traw_us);
      int32_t traw_mm = traw_to_mm(traw_us);
      fprintf(fp, "TRAW=%dus(%dmm)\n", traw_us, traw_mm);
    }

    dly_tsk(50*1000);  /* 50ms周期 */
  }

  hub_system_shutdown();

  /* タスク終了 */
  ext_tsk();
}
