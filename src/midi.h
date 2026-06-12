#ifndef MIDI_H
#define MIDI_H

int midi_init(unsigned enabled);
void midi_shutdown(void);
int midi_has_events(void);
int midi_pop_event(int *note, int *noteon, int *velocity, int *channel);

#endif
