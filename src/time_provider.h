#ifndef TIME_PROVIDER_H
#define TIME_PROVIDER_H

extern float time_delta;

void  reset_time(void);
float get_time(void);

void tick_time_delta(void);

#endif // TIME_PROVIDER_H
