#include "kernel_cfg.h"
#include "app.h"

#include <stdio.h>
#include <spike/hub/display.h>
#include <spike/hub/speaker.h>
#include <spike/hub/system.h>
#include <serial/serial.h>
#include <serial/newlib.h>
#include <syssvc/serial.h>
#include <spike/pup/ultrasonicsensor.h>

#define beep() hub_speaker_play_tone(NOTE_C4, 100)
static const pbio_port_id_t
  sonic_sensor_port    = PBIO_PORT_ID_F;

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
  while (1) {

    int dist = pup_ultrasonic_sensor_distance(sonic);  /* DISTL[mm] */

    /* pbioを直接叩いてTRAW(生の往復エコー時間[us])も読む。
       DISTLとTRAWを毎周期行き来するのはモード切替のたび50ms掛かるため
       本来は避けるべきだが、本プログラムは両方式を見比べるための
       検証用なので許容する。 */
    int32_t traw_us = 0;
    pup_device_get_values(sonic, PBIO_IODEV_MODE_PUP_ULTRASONIC_SENSOR__TRAW, &traw_us);
    int32_t traw_mm = traw_to_mm(traw_us);

    fprintf(fp, "DISTL=%dmm TRAW=%dus(%dmm)\n", dist, traw_us, traw_mm);

  }

  hub_system_shutdown();

  /* タスク終了 */
  ext_tsk();
}
