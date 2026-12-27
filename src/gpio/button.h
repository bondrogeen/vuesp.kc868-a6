#ifndef VUESP_DEVICE_BUTTON_H
#define VUESP_DEVICE_BUTTON_H

#define LONG_PRESS_TIME 1000
#define REPEAT_START_TIME 2000
#define REPEAT_INTERVAL 100
// Окно после отпускания для накопления серии нажатий в один btn_c/port_c count.
#define CLICK_WINDOW 1000

#define EVENT_NONE 0
#define EVENT_LONG_PRESS 1
#define EVENT_REPEAT 2
#define EVENT_CLICK 3

#endif
