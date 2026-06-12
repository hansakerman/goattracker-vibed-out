#include "midi.h"

#ifdef __APPLE__

#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>
#include <pthread.h>

#define MIDI_QUEUE_SIZE 256

typedef struct
{
  unsigned char note;
  unsigned char velocity;
  unsigned char channel;
  unsigned char noteon;
} MIDIEVENT;

static MIDIClientRef midiclient = 0;
static MIDIPortRef midiinputport = 0;
static int midirunning = 0;
static MIDIEVENT midiqueue[MIDI_QUEUE_SIZE];
static int midiqueuehead = 0;
static int midiqueuetail = 0;
static pthread_mutex_t midimutex = PTHREAD_MUTEX_INITIALIZER;

static int queueisempty(void)
{
  return midiqueuehead == midiqueuetail;
}

static int queueisfull(void)
{
  return ((midiqueuetail + 1) % MIDI_QUEUE_SIZE) == midiqueuehead;
}

static void enqueuemidievent(unsigned char note, unsigned char velocity, unsigned char channel, unsigned char noteon)
{
  pthread_mutex_lock(&midimutex);
  if (!queueisfull())
  {
    midiqueue[midiqueuetail].note = note;
    midiqueue[midiqueuetail].velocity = velocity;
    midiqueue[midiqueuetail].channel = channel;
    midiqueue[midiqueuetail].noteon = noteon;
    midiqueuetail = (midiqueuetail + 1) % MIDI_QUEUE_SIZE;
  }
  pthread_mutex_unlock(&midimutex);
}

static void handlemidibytes(const Byte *data, UInt16 length)
{
  UInt16 i = 0;
  unsigned char runningstatus = 0;

  while (i < length)
  {
    unsigned char status;
    unsigned char command;
    unsigned char channel;
    unsigned char note;
    unsigned char velocity;

    if (data[i] & 0x80)
    {
      status = data[i++];
      if (status < 0xf0)
      {
        runningstatus = status;
      }
      else
      {
        runningstatus = 0;
      }
    }
    else
    {
      if (!runningstatus)
      {
        i++;
        continue;
      }
      status = runningstatus;
    }

    command = status & 0xf0;
    channel = status & 0x0f;

    switch (command)
    {
      case 0x80:
      case 0x90:
      if (i + 1 >= length) return;
      note = data[i++];
      velocity = data[i++];
      enqueuemidievent(note, velocity, channel, (command == 0x90) && velocity);
      break;

      case 0xa0:
      case 0xb0:
      case 0xe0:
      if (i + 1 >= length) return;
      i += 2;
      break;

      case 0xc0:
      case 0xd0:
      if (i >= length) return;
      i += 1;
      break;

      default:
      break;
    }
  }
}

static void midireadcallback(const MIDIPacketList *pktlist, void *readprocrefcon, void *srcconnrefcon)
{
  const MIDIPacket *packet = &pktlist->packet[0];
  unsigned int p;

  (void)readprocrefcon;
  (void)srcconnrefcon;

  for (p = 0; p < pktlist->numPackets; p++)
  {
    handlemidibytes(packet->data, packet->length);
    packet = MIDIPacketNext(packet);
  }
}

int midi_init(unsigned enabled)
{
  ItemCount c;
  ItemCount numsources;
  OSStatus err;

  if (!enabled) return 1;
  if (midirunning) return 1;

  err = MIDIClientCreate(CFSTR("GoatTracker MIDI"), NULL, NULL, &midiclient);
  if (err) goto fail;

  err = MIDIInputPortCreate(midiclient, CFSTR("GoatTracker MIDI Input"), midireadcallback, NULL, &midiinputport);
  if (err) goto fail;

  numsources = MIDIGetNumberOfSources();
  for (c = 0; c < numsources; c++)
  {
    MIDIEndpointRef src = MIDIGetSource(c);
    if (src)
    {
      err = MIDIPortConnectSource(midiinputport, src, NULL);
      if (err) goto fail;
    }
  }

  midirunning = 1;
  return 1;

fail:
  if (midiinputport)
  {
    MIDIPortDispose(midiinputport);
    midiinputport = 0;
  }
  if (midiclient)
  {
    MIDIClientDispose(midiclient);
    midiclient = 0;
  }
  midirunning = 0;
  return 0;
}

void midi_shutdown(void)
{
  if (midiinputport)
  {
    MIDIPortDispose(midiinputport);
    midiinputport = 0;
  }
  if (midiclient)
  {
    MIDIClientDispose(midiclient);
    midiclient = 0;
  }
  midirunning = 0;
}

int midi_has_events(void)
{
  int hasevents;
  pthread_mutex_lock(&midimutex);
  hasevents = !queueisempty();
  pthread_mutex_unlock(&midimutex);
  return hasevents;
}

int midi_pop_event(int *note, int *noteon, int *velocity, int *channel)
{
  MIDIEVENT event;

  pthread_mutex_lock(&midimutex);
  if (queueisempty())
  {
    pthread_mutex_unlock(&midimutex);
    return 0;
  }
  event = midiqueue[midiqueuehead];
  midiqueuehead = (midiqueuehead + 1) % MIDI_QUEUE_SIZE;
  pthread_mutex_unlock(&midimutex);

  if (note) *note = event.note;
  if (noteon) *noteon = event.noteon;
  if (velocity) *velocity = event.velocity;
  if (channel) *channel = event.channel;
  return 1;
}

#else

int midi_init(unsigned enabled)
{
  if (enabled) return 0;
  return 1;
}

void midi_shutdown(void)
{
}

int midi_has_events(void)
{
  return 0;
}

int midi_pop_event(int *note, int *noteon, int *velocity, int *channel)
{
  (void)note;
  (void)noteon;
  (void)velocity;
  (void)channel;
  return 0;
}

#endif
