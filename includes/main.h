// SPDX-License-Identifier: MIT
// Created by redma on 12/14/2026.
//

#ifndef DOORS_MAIN_HEADER_H
#define DOORS_MAIN_HEADER_H

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

// ReSharper disable CppUnusedIncludeDirective
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <time.h>
#include <string.h>
#include <ctype.h>


#ifdef __WIN32
    #include <windows.h> //for Sleep()
    #include <conio.h> // for getch() and kbhit()

    #define NTFY_FORMAT "start /B curl -d \"%s\" ntfy.sh/%s > NUL 2>&1"
#else
    #define NTFY_FORMAT "curl -d \"%s\" ntfy.sh/%s > /dev/null 2>&1 &"
#endif

#include "rtl-sdr.h"
#include "StringViews.h"

//device settings
#define FREQUENCY_DEF (345 * 1000 * 1000) //345Mhz
#define SAMPLES_PER_SECOND_DEF 1000000 //I took the default value from URH for easy conversion
#define BUFFER_SIZE_DEF 1048576 //must be mult of 512, aprox. 0.5 seconds of recording because each sample is 2 values in an I/Q pair
#define GAIN_DEF 250 //25.0 db
#define GAIN_MODE_DEF 1 //0 for auto, 1 for manual
#define DEVICE_NAME_LENGTH_MAX 40 //Arbitrary number that seems long enough

//receiving settings
#define THRESHOLD_DEF 0.0508//((0.00546+0.1)/2) //background noise is ~ 0.005 to 0.02 depending on the area in my testing
#define SAMPLES_PER_SIGNAL_DEF 130 //default numbers of samples per signal
#define SIGNAL_CHANGE_THRESHOLD_DEF 30 //after x competitive signals have changed we consider the signal changed
#define SET_SCALE 127.5
#define SET_RANGE 127.5
#define MESSAGE_GAP_DEF 10 //more than this many bits with no change is considered a new message
#define MAX_MESSAGE_SIZE_DEF 64 //the whole message from the door transmitter fits inside 64 bits of manchester
#define MIN_MESSAGE_SYMBOLS_DEF 100 //the minimum number of symbols that must be in a message for it to be valid
#define MESSAGE_BOARD_DEF "PleaseDontUseThisDefaultName" //DO NOT USE THIS NAME, IT IS ONLY A PLACEHOLDER
#define NO_CONNECTED_DEVICES_WAIT_DEF 5 //wait this many seconds before checking if any devices are connected when none are found
#define DO_CALIBRATION_DEF 1 //boolean value, should we do the calibration on startup

//time
#define BACKGROUND_NOISE_MEASURE_TIME_DEF 3 //how long we measure the background noise before moving on to read the sensor's signals in the calibration
#define SECONDS_IN_MINUTE 60
#define SECONDS_IN_HOUR (SECONDS_IN_MINUTE * 60)
#define SECONDS_IN_DAY (SECONDS_IN_HOUR*24)
#define SECONDS_IN_MONTH28 (SECONDS_IN_DAY*28)
#define SECONDS_IN_MONTH29 (SECONDS_IN_DAY*29)
#define SECONDS_IN_MONTH30 (SECONDS_IN_DAY*30)
#define SECONDS_IN_MONTH31 (SECONDS_IN_DAY*31)
#define SECONDS_IN_YEAR (SECONDS_IN_DAY*365)
#define SECONDS_IN_LEAP_YEAR (SECONDS_IN_YEAR+SECONDS_IN_DAY)
#define EPOCH_YEAR 1970 //unix epoch year

//messages
#define CLOSE_DEF 0x80 //the code the sensor sends when it closes
#define OPEN_DEF 0xa0 //the code the sensor sends when it opens
#define TAMPER_OPEN_DEF 0xe0 //the code the sensor sends when the tamper button is released
#define TAMPER_CLOSE_DEF 0x80 //the code the sensor sends when the tamper button is pressed
#define ALIVE_DEF 0xA4 //the code the sensor sends to say "I'm Alive"

//File save and load
#define MAX_SETTING_LENGTH 100 //the max number of characters allowed in one line of a settings or config file
#define CONFIG_FILE_NAME "config"

/**
 * Stores the raw signals from the device.
 * @param index the index of the end of the data + 1, where we will write to next
 * @param *arr an array of integers
 */
typedef struct SignalStorage {
    size_t index;
    int arr[MAX_MESSAGE_SIZE_DEF * 4];
} SignalStorage;

/**
 * Stores the values to set the settings in the receiver
 * and sets the messages that the receiver is listening for.
 * All receiving and device related settings live here.
 * @param frequency The frequency that the dongle is listening for
 * @param samples_per_second The number of times that the device will record the current signal per second
 * @param buffer_size The number of bytes in the buffer. Each I/Q sample uses 2 bytes. Must be a multiple of 512
 * @param gain Gain in 10ths of a dB. Ex: 22.9dB = 229. Only applies on gain_mode 1.
 * @param gain_mode 0 for automatic gain, 1 for manual gain. Note: automatic will adjust as the program runs and may cause misreads of the signal
 * @param threshold Values at or above this value are considered a high signal
 * @param samples_per_signal The number of samples that are considered 1 signal
 * @param signal_change_threshold How many concurrent signals must change for the signal to be considered changed
 * @param message_gap How many concurrent low or high signals signifies that we are not receiving a signal anymore
 * @param close The code the sensor sends when it closes
 * @param open The code the sensor sends when it opens
 * @param tamper_open The code the sensor sends when the tamper switch is released
 * @param tamper_close The code the sensor sends when the tamper switch is pressed
 * @param alive The code the sensor sends on a set interval to say "I'm still alive"
 * @param do_calibration 1 to enable calibration, 0 to disable
 * @param max_message_size The maximum length of a message in bits
 * @param min_message_symbols The minimum number of symbols (I/Q pairs) for a message to be considered valid
 * @param background_noise_measure_time How many seconds the program should record background noise before listening for signals in the calibration step
 */
typedef struct rtlsdr {
    uint32_t frequency;
    uint32_t samples_per_second;
    int buffer_size;
    int gain;
    int gain_mode;
    double threshold;
    int samples_per_signal;
    int signal_change_threshold;
    int message_gap;
    int close;
    int open;
    int tamper_open;
    int tamper_close;
    int alive;
    int do_calibration;
    int max_message_size;
    int min_message_symbols;
    int background_noise_measure_time;
} rtlsdr;

/**
 * The settings for the general program that are not device specific.
 * @param message_board The message board where ntfy notifications will be sent.
 * @param no_connected_devices_wait The number of seconds that the program waits before rechecking for a connected dongle when none are found
 */
typedef struct config {
    char *message_board;
    int no_connected_devices_wait;
} config;

//Receiving
int readMessage(rtlsdr_dev_t*, const rtlsdr *, SignalStorage*, const config*);

//Translation from radio
int raw_to_manchester(const SignalStorage*, int*, int); //takes an array of raw bits and converts it into manchester
void getEvent(const int * arr, int*, int*);
char* makeMessageString(const int *, const int *, const rtlsdr *, int);

//sending a notification
int send_ntfy(int, int, const config *,const rtlsdr *);

//Translation to radio

//Sending

//Utility
int initReceiver(rtlsdr_dev_t **, rtlsdr *, int);
char *getEventString(int, const rtlsdr*);
char *getTime(void);
void wait(int);
int checkEsc(void); //windows only

//SignalStorage Struct
int append(SignalStorage*, int );
void resetStorage(SignalStorage*);
void printStorage(const SignalStorage*);

//calibration
double measurePeak(rtlsdr_dev_t *, uint32_t, const rtlsdr *);
double calibrateThreshold(rtlsdr_dev_t *, const rtlsdr *);

//File save and load
int loadDeviceSettings(const char* , rtlsdr*);
int loadConfig(config*);
char ***loadFile(const char *filename);
int getIntSetting(char****, const char*);
void setIntSetting(int*, int, const char*);
double getDoubleSetting(char****, const char*);
void setDoubleSetting(double*, double, const char*);
char* getStringSetting( char****, const char*);
void setStringSetting( char**, char*, const char*);

#endif //DOORS_MAIN_HEADER_H