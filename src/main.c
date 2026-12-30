// SPDX-License-Identifier: MIT
/*********************************************
 * ---- Honeywell based door sensor alarm system ----
 * By Kyle Dickson (@KyleDicksonx)
 * Contact: KyleO.Dickson@gmail.com
 *
 *
 ********************************************/

#include "../includes/main.h"

//Main ------------------------------------------------------
/**
 *
 * @return 0 if the program exits normally
 *         1 if the receiver initialization failed
 */
int main(void) {
    int code = 0;
    rtlsdr_dev_t *device = NULL;
    rtlsdr deviceSettings = {
        .frequency = FREQUENCY_DEF,
        .samples_per_second = SAMPLES_PER_SECOND_DEF,
        .buffer_size = BUFFER_SIZE_DEF,
        .gain = GAIN_DEF,
        .gain_mode = GAIN_MODE_DEF,
        .threshold = THRESHOLD_DEF,
        .samples_per_signal = SAMPLES_PER_SIGNAL_DEF,
        .signal_change_threshold = SIGNAL_CHANGE_THRESHOLD_DEF,
        .message_gap = MESSAGE_GAP_DEF,
        .close = CLOSE_DEF,
        .open = OPEN_DEF,
        .tamper_open = TAMPER_OPEN_DEF,
        .tamper_close = TAMPER_CLOSE_DEF,
        .alive = ALIVE_DEF,
        .do_calibration = DO_CALIBRATION_DEF,
        .max_message_size = MAX_MESSAGE_SIZE_DEF,
        .min_message_symbols = MIN_MESSAGE_SYMBOLS_DEF,
        .background_noise_measure_time = BACKGROUND_NOISE_MEASURE_TIME_DEF,
    };
    config configSettings = {
        .message_board = MESSAGE_BOARD_DEF,
        .no_connected_devices_wait = NO_CONNECTED_DEVICES_WAIT_DEF,
    };

    //load config settings from file
    const int loadConfigCode = loadConfig( &configSettings);
    if ( loadConfigCode > 0 ) {
        printf("Config settings file failed to load with code %d\n", loadConfigCode);
    } else {
        puts("Config settings loaded successfully.");
    }

    //init receiver and load device settings
    if ( initReceiver(&device, &deviceSettings, configSettings.no_connected_devices_wait) > 0 ) {
        printf("Receiver initialization failed.\n");
        code = 1;

    } else {
        printf("Receiver initialization succeeded\n");
        int errCode = 0, running = 1;
        SignalStorage storage = {
            .index = 0,
            .arr = {0}
        };

        //we assume that only one device is plugged in, or that the device that we are using is the first one (index 0)
        const char *name = rtlsdr_get_device_name( 0 );
        printf("Device name: %s\n", name);

        //do the calibration if it is enabled
        if ( deviceSettings.do_calibration ) {
            calibrateThreshold(device, &deviceSettings);
        }

        puts("Listening for messages...");
        while (running == 1) {
            puts("main loop");
            if ( (errCode = readMessage(device, &deviceSettings, &storage, &configSettings)) < 0) {

                //display error message based on code
                if (errCode == -1) { //error reading from device
                    puts("Device Error. Reconnecting...");
                } else if ( errCode == -5) { //malloc error
                    puts("Memory Error. Unable to read message.");
                } else { //unknown problem, likely from rtlsdr_read_sync in readMessage
                    printf("Device failure with code %d\n", errCode);
                }
                rtlsdr_close(device); //close the connection with the potentially malfunctioning device
                device = NULL;

                //reconnect to the device
                if (initReceiver(&device, &deviceSettings, configSettings.no_connected_devices_wait ) > 0) {
                    printf("Receiver initialization failed.\n");
                } else {
                    printf("Receiver initialization succeeded\n");
                }
            }

#ifdef __WIN32 //conio.h is only on windows
            //break the loop when esc is pressed
            if ( checkEsc() ) running = 0;
#endif

        }
        free(configSettings.message_board);
        rtlsdr_close(device);
    }
    return code;
}

//receiving ---------------------------------------------------------------------------------------------------------

/**
 * Gets the transmission from the device. Converts it into a stream of high and low signals,
 * send it off to be decoded and then finally sends out the message to the console and to the web.
 * @param device A pointer to the rtlsdr_dev device that is currently active
 * @param device_settings
 * @param storage A pointer to a SignalStorage struct
 * @param config_settings
 * @return 0 on success.
 *         -5 on malloc failure
 *         The error code from rtlsdr_read_sync on failure.
 */
int readMessage(rtlsdr_dev_t* device, const rtlsdr * device_settings, SignalStorage *storage, const config * config_settings ) {
    rtlsdr_reset_buffer(device);
    resetStorage(storage);

    uint8_t *buffer = malloc( sizeof(char) * device_settings->buffer_size); //malloc required because array can overflow stack frame
    if ( buffer == NULL ) return -5;

    int countRead = 0, difference = 0, state = 0, signal = 0;
    long run = 0;

    /* Imagine a 2d graph.
     * I is how far left/right the signal is
     * Q is how far up/down the signal is
     * magnitude is how far the signal is from 0,0
     * Magnitude is used for threshold comparisons because I and Q swing positive
     * and negative whereas the magnitude is just the absolute strength of the signal
     */
    double I = 0, Q = 0, magnitude = 0, peak = 0;

    //return if the read fails
    if ( (signal = rtlsdr_read_sync(device, buffer, device_settings->buffer_size, &countRead)) < 0) {
        free(buffer);
        return signal;
    }

    peak = 0;
    //for each I Q pair read into the buffer
    for (int i = 0; i + 1 < countRead; i += 2) {
        /* I and Q start as raw 0-255 numbers
         * subtracting sets them to -127.5 to 127.5
         * dividing sets the scale to -1 to +1
         */
        I = (buffer[i] - SET_RANGE) / SET_SCALE;
        Q = (buffer[i + 1] - SET_RANGE) / SET_SCALE;
        magnitude = sqrt(I * I + Q * Q);
        if (magnitude > peak) peak = magnitude;

        signal = sqrt(I * I + Q * Q) > device_settings->threshold; //0 or 1
        run++;

        //increase difference if the signal has changed
        difference = signal != state ? difference + 1 : 0;

        //if the signal changes for SIGNAL_CHANGE_THRESHOLD signals in a row
        //then the signal really has switched from 1-0 or 0-1.
        if (difference >= device_settings->signal_change_threshold) {
            //run - dif is the number of samples the old state lasted
            const int bits = (int)((run - difference + device_settings->samples_per_signal / 2) / device_settings->samples_per_signal);  // rounded

            if (bits > device_settings->message_gap) {
                // long gap: the prev message is finished, send message and clear storage
                if (storage->index >= device_settings->min_message_symbols) {

                    if (storage->index % 2) append(storage, 0); //add the trailing 0 if it was removed by the gap

                    //max + 1 because index 0 holds length so we need 1 extra
                    int manchester[device_settings->max_message_size + 1];

                    //if the decoding succeeded
                    if ( raw_to_manchester(storage, manchester, device_settings->max_message_size) == 0 ) {
                        int event, deviceId;
                        getEvent( manchester, &deviceId, &event);
                        char *message = makeMessageString(&deviceId, &event, device_settings, device_settings->max_message_size);
                        if ( message == NULL ) return -5;
                        printf("%s\n", message);
                        free(message);
                        if ( send_ntfy( deviceId, event, config_settings, device_settings) == 2 ) {
                            puts("ntfy send failed");
                        }
                    } else {
                        puts("Manchester decoding failed");
                    }

                }
                resetStorage(storage); //clears the device's buffer
                if (state == 0) append(storage, 0);   //add leading 0 that was eaten by the gap if the message ended in 0
            } else {
                //append all of the matching bits to the storage
                for (int b = 0; b < bits; b++) {
                    append(storage, state);   // old state, repeated once per bit
                }
            }

            state = signal;
            run = difference;
            difference = 0;
        }
    }
    fflush(stdout);
    free(buffer);
    return 0;
}

//radio 2 data ------------------------------------------------

/**
 * Takes a an array of signal bytes and converts it into an array
 * of data bytes using the manchester encoding scheme.
 * Manchester encoding scheme:
 * Bits are paired off and each pair represents 0 or 1.
 * A high to low signal represents a 0.
 * A low to high signal represents a 1.
 * Data starts at index 1. Index 0 contains the number of data bits + 1. aka the length of the array
 *
 * @param signals A pointer to a SignalStorage struct
 * @param data An array of ints containing the parsed data.
 *      The array will contain a 1 for high signal at 0 for low signal at each interval
 * @param max_message_size The maximum allowed length of a message in bits
 * @return an array of bits where the first index contains the length of the array including index 0
 */
int raw_to_manchester(const SignalStorage* signals, int* data, const int max_message_size) {
    int len = 0;
    if (signals-> index < max_message_size) return 1; //reject all messages that are not full messages

    //for each pair of signals, aka for each Manchester bit
    for ( size_t i = 0; i + 1 < signals->index; i += 2 ) {
        if ( signals->arr[i] == signals->arr[i + 1] ) return 2; //end on 00 or 11 pair
        if ( len >= max_message_size) return 3;//end if the message is too long

        //Use the 2nd bit as the data bit because 10 is 0 and 01 is 1
        data[++len] = signals->arr[i+1];
    }
    data[0] = len;

    return 0;
}

/**
 * Sets device and event to the cosponsoring fields from the message.
 * @param arr An array of integers representing the decoded binary data from the device.
 * @param device A pointer to an int where the ID of the device will be stored
 * @param event A pointer to an int where the ID of the event will be stored
 */
void getEvent(const int * arr, int *device, int *event) {
    /*
     * Skip 1 for bit count
     *      16 for preamble
     *      4 for chanel
     */
    int index = 21;
    int temp = 0;

    //serial number 20 bit
    for ( int i = 0; i < 20; i++) {
        temp = temp << 1;
        temp += arr[index++];

    }
    //printf("Serial Number: %05x\n", temp);
    *device = temp;
    temp = 0;
    //event 8 bit
    for ( int i = 0; i < 8; i++) {
        temp = temp << 1;
        temp += arr[index++];

    }
    //printf("Event: %d\n", temp);
    *event = temp;
    //crc 16 bit
}

/**
 * Takes a device ID and event ID and coverts it into a string
 * in the following format: "Device [Device ID] [Event Name] [Current Time]"
 * @param device The ID of the device that sent the message
 * @param event An int array containing the binary representation of the event
 * @param settings a pointer to a rtlsdr struct
 * @param max_message_size The max allowed length of a message in bits
 * @return A formatted string with the name of the event, the device id, and current time
 */
char* makeMessageString(const int *device, const int *event, const rtlsdr * settings, const int max_message_size) {
    char *message = malloc( sizeof(char) * max_message_size);
    if ( message == NULL ) return NULL;

    char* time = getTime();
    if (time == NULL) {
        free(message);
        return "(Error getting time)";
    }

    sprintf(message, "Device %05x %s %s", *device, getEventString(*event, settings), time);
    return message;
}

//send a notification ------------------------------------------------
/**
 * Sends a message to the ntfy app on the given message board.
 * Note: Two or more devices transmitting at the same time may cause repeated notifications from the same device
 * @param device The ID of the device that sent the message
 * @param event The ID of the event
 * @param config_settings a pointer to a config struct with the loaded settings
 * @param device_settings a pointer to an rtlsdr struct with the loaded settings
 * @return
 */
int send_ntfy(const int device, const int event, const config * config_settings, const rtlsdr * device_settings) {
    static time_t last_sent = 0;
    static int last_event = 0;
    static int last_device = 0;

    //if three seconds have not passed since the last message with the same code
    if ( time(NULL) < last_sent + 3 && event == last_event && device == last_device ) {
        return 1;
    }
    time(&last_sent);
    last_event = event;
    last_device = device;

    char cmd[256];
    char* message = makeMessageString(&device, &event, device_settings, device_settings->max_message_size);
    if (message == NULL) return 3;
    snprintf(cmd, sizeof(cmd), NTFY_FORMAT, message, config_settings->message_board);

    free(message);
    if ( system(cmd) == 1) return 2;
    //printf("Command: %s", cmd);
    return 0;
}


//data 2 radio ---------------------------------------------------------

//transmitting -------------------------------------------------

//utils -----------------------------------------------------
/**
 * Opens the RTLSDR device and assigns a pointer to it.
 * Sets the settings for the device from the values in the rtlsdr struct.
 * Clears the buffer to prepare it for input and flush anything we don't want.
 *
 * @param device A pointer to an rtlsdr_dev_t. Will be overwritten on success so a pass NULL pointer.
 * @param settings a pointer to an rtlsdr struct with the loaded settings
 * @param wait_time How many seconds to wait before attempting to reconnect when no devices are found
 * @return 0 on success
 *    2 if the device opening fails.
 */
int initReceiver(rtlsdr_dev_t ** device, rtlsdr * settings, const int wait_time) {
    int code = 0, loops = 0;
    const uint32_t index = 0;

    //check for a whole day for a device then stop
    while ( rtlsdr_get_device_count() < 1 && loops++ < SECONDS_IN_DAY/wait_time) {
        printf("No connected devices found.\nTrying again in %d seconds...\n", wait_time);
        wait(wait_time);
    }

    //if there was an error opening the device
    if (rtlsdr_open(device, index) < 0) {
        code =  2;
    } else {
        //load device specific settings
        const char *name = rtlsdr_get_device_name(index);

        const int loadSettingsCode = loadDeviceSettings(name, settings);
        if ( loadSettingsCode == 1 ) {
            puts("Device settings failed to load. File opening error.");
        } else {
            puts("Finished loading device settings.");
        }
        //printf("LoadCode: %d\n", loadCode);

        rtlsdr_set_center_freq(*device, settings->frequency);
        rtlsdr_set_sample_rate(*device, settings->samples_per_second);
        rtlsdr_set_tuner_gain_mode(*device, settings->gain_mode);
        rtlsdr_set_tuner_gain(*device, settings->gain);
        rtlsdr_reset_buffer(*device);


    }
    fflush(stdout); //make sure all settings and init messages display
    return code;
}

/**
 * Compares the given event id to the stored event ids and
 * returns the name of the matching event.
 * @param event The ID of the event
 * @param settings a pointer to an rtlsdr struct with the loaded settings
 * @return
 */
char *getEventString(const int event, const rtlsdr * settings) {
    static char message[32];   //pointers to a static can be returned without needed heap allocation

    if (event == settings->open) {
        return "Open";
    }
    if (event == settings->close) {
        return "Close";
    }
    if (event == settings->tamper_open) {
        return "Tamper Open";
    }
    if (event == settings->tamper_close) {
        return "Tamper Close";
    }
    if (event == settings->alive) {
        return "Alive";
    }

    snprintf(message, sizeof(message), "No Known Event (%d)", event);
    return message;
}

/**
 * Fetches the current time and returns a formatted string
 * in the following format %Y-%m-%d %H:%M:%S
 * @return A string containing the formatted time
 */
char* getTime(void) {
    static char sTime[20];
    time_t t = time(NULL);
    struct tm tm;

#ifdef _WIN32
    if (localtime_s(&tm, &t) != 0) {
        return NULL;
    }
#else
    if (localtime_r(&t, &tm) == NULL) {
        return NULL;
    }
#endif

    strftime(sTime, 20, "%Y-%m-%d %H:%M:%S", &tm);
    return sTime;
}

/**
 * //see https://www.geeksforgeeks.org/c/time-delay-c/
 * Uses the windows sleep to wait a given number of seconds if we are on windows.
 * Otherwise we waste a whole cpu core counting as a wait.
 * @param seconds How many seconds to stall the program
 */
void wait( const int seconds ) {
#ifndef _WIN32
    const clock_t startTime = clock();

    while (clock() - startTime < seconds * CLOCKS_PER_SEC);
#else
    Sleep((DWORD) seconds * 1000);
#endif
}

/**
 * Note: The check does not work in Clion but it works in terminal.
 * Unfortunately conio.h is not implemented on linux
 * @return 1 if esc is pressed, 0 otherwise.
 *      If __WIN32 is not defined always returns 0.
 */
int checkEsc(void) {
#ifdef __WIN32
    if ( kbhit() ) {
        const int c = getch();
        if ( c == '\x1B') {
            return 1;
        }
    }
#endif
    return 0;

}

//SignalStorage Struct ------------------------------------------------------
/**
 * Adds the current value to the end of the data in the array
 * if we haven't reached the end of the array yet.
 * @param signals a pointer to a SignalStorage struct
 * @param value the value to append to the SignalStorage data
 * @return 1 if the end of the array is reached and we can not write any more data to this message
 *      0 on write success
 */
int append( SignalStorage* signals, const int value) {

    if (signals->index < MAX_MESSAGE_SIZE_DEF * 4) {
        signals->arr[signals->index++] = value;
    } else {
        return 1;
    }
    return 0;
}

/**
 * Resets all indices of the arr in the given SignalStorage struct
 * to 0 until we reach the value of index.
 * @param signals A SignalStorage struct
 */
void resetStorage(SignalStorage* signals) {
    for (size_t i = 0; i < signals->index; i++) {
        signals->arr[i] = 0;
    }
    signals->index = 0;
}

/**
 * Prints out the signal bits contained in the arr of
 * a SignalStorage struct. The bits are printed in a single
 * line as a large binary number.
 * @param signals A SignalStorage struct
 */
void printStorage(const SignalStorage* signals) {
    //puts("p");
    for ( size_t i = 0; i < signals->index; i++) {
        printf("%d", signals->arr[i]);
    }
    printf("\n");
}

/**
 * Reads samples for the given number of seconds and returns the strongest magnitude seen.
 * @param device a pointe to the opened device
 * @param seconds How many seconds to measure the peak
 * @param settings a pointer to an rtlsdr struct with the loaded settings
 * @return peak magnitude.
 *          -1 if read fails
 */
double measurePeak(rtlsdr_dev_t *device, const uint32_t seconds, const rtlsdr * settings) {
    uint8_t *buffer = malloc(sizeof(char) * settings->buffer_size); //malloc required because array can overflow stack frame
    if ( buffer == NULL ) {
        return -1;
    }
    int countRead = 0;
    double peak = 0;

    // each sample is 2 bytes, so this is how many buffers cover the requested time
    const long buffers = (seconds * settings->samples_per_second * 2 + settings->buffer_size - 1) / settings->buffer_size;

    rtlsdr_reset_buffer(device);   // throw away anything captured while the prompt was showing
    for (long b = 0; b < buffers; b++) {
        if (rtlsdr_read_sync(device, buffer, settings->buffer_size, &countRead) != 0) {
            free(buffer);
            return -1;
        }
        for (int i = 0; i + 1 < countRead; i += 2) {
            const double I = (buffer[i]     - SET_RANGE) / SET_SCALE;
            const double Q = (buffer[i + 1] - SET_RANGE) / SET_SCALE;
            const double magnitude = sqrt(I * I + Q * Q);
            if (magnitude > peak) peak = magnitude;
        }
    }
    free(buffer);
    return peak;
}

/**
 * Listens to the background noise and transmission strength and calculates
 * what the signal threshold should be.
 * @param device a pointe to the opened device
 * @param settings a pointer to an rtlsdr struct with the loaded settings
 * @return the suggested threshold or -1 if the read failed or -2 if no clear signal was received
 */
double calibrateThreshold(rtlsdr_dev_t *device, const rtlsdr * settings) {
    printf("Measuring background noise (%d).", settings->background_noise_measure_time);
    const double noise = measurePeak(device, (uint32_t) settings->background_noise_measure_time, settings); //cast should be safe, we are only working with small numbers

    printf("Open and close the sensor repeatedly (%d)", settings->background_noise_measure_time);
    const double signal = measurePeak(device, 5, settings);

    if (noise < 0 || signal < 0) {
        puts("Read failed");
        return -1;
    }
    printf("Noise peak: %.4f   Signal peak: %.4f\n", noise, signal);

    if (signal < noise * 2) {
        puts("No clear signal received. Check frequency, gain, and sensor.");
        return -2;
    }

    const double suggested = (noise + signal) / 4; //4 should be ok, more testing needed
    printf("Suggested threshold: %.4f\n", suggested);
    return suggested;
}

//file save and load -----------------------------------------------------------
/**
 *
 * @param filename The name of the file that the settings will be loaded from
 * @param settings A pointer to a rtlsdr struct, the data is overwritten with the data loaded
 *                  from the file
 * @return 0 on success
 *         1 on failure to load the file
 *         2 if a null pointer was passed to this function for settings
 */
int loadDeviceSettings(const char* filename, rtlsdr *settings) {
    int code = 0;

    char ***settingsArray = loadFile(filename);
    if (settingsArray == NULL) {
        code = 1;
    } else if (settings == NULL) {
        code = 2;
    } else {

        int frequency = FREQUENCY_DEF;
        int samples_per_second = SAMPLES_PER_SECOND_DEF;
        int buffer_size = BUFFER_SIZE_DEF;
        int gain = GAIN_DEF, gain_mode = GAIN_MODE_DEF;
        double threshold = THRESHOLD_DEF;
        int samples_per_signal = SAMPLES_PER_SIGNAL_DEF;
        int signal_change_threshold = SIGNAL_CHANGE_THRESHOLD_DEF;
        int message_gap = MESSAGE_GAP_DEF;
        int close = CLOSE_DEF, open = OPEN_DEF;
        int tamper_open = TAMPER_OPEN_DEF, tamper_close = TAMPER_CLOSE_DEF;
        int alive = ALIVE_DEF;
        int do_calibration = DO_CALIBRATION_DEF;
        int max_message_size = MAX_MESSAGE_SIZE_DEF;
        int min_message_symbols = MIN_MESSAGE_SYMBOLS_DEF;
        int background_noise_measure_time = BACKGROUND_NOISE_MEASURE_TIME_DEF;

        //print fetched values dbg
        // const size_t length = strtoul(settingsArray[0][0], NULL, 10);
        // printf("Settings Length dbg: %zu\n", length);
        //  for ( size_t i = 1; i < length; i++ ) {
        //      printf("%s = %s\n", settingsArray[i][0], settingsArray[i][1]);//dbg
        //  }

        //int settings ---------------------------------
        char *int_setting_names[] = {
            "frequency", "samples_per_second", "buffer_size", "gain", "gain_mode", "samples_per_signal",
            "signal_change_threshold", "message_gap", "close", "open", "tamper_open", "tamper_close", "alive",
            "do_calibration", "max_message_size", "min_message_symbols", "background_noise_measure_time",
        };
        int *int_setting_pointers[] = {
            &frequency, &samples_per_second, &buffer_size, &gain, &gain_mode, &samples_per_signal,
            &signal_change_threshold, &message_gap, &close, &open, &tamper_open, &tamper_close, &alive,
            &do_calibration, &max_message_size, &min_message_symbols, &background_noise_measure_time
        };

        for (size_t i = 0; i < sizeof(int_setting_names)/sizeof(int_setting_names[0]); i++) {
            setIntSetting(int_setting_pointers[i], getIntSetting(&settingsArray, int_setting_names[i]), int_setting_names[i]);
        }

        //double settings ---------------------------
        char *double_setting_names[] = {
            "threshold"
        };
        double *double_setting_pointers[] = {
            &threshold
        };
        for (size_t i = 0; i < sizeof(double_setting_names)/sizeof(double_setting_names[0]); i++) {
            setDoubleSetting(double_setting_pointers[i], getDoubleSetting(&settingsArray, double_setting_names[i]), double_setting_names[i]);
        }


        const rtlsdr temp_rtlsdr = {
            .frequency = (uint32_t) frequency, //Cast is safe because INT32_MAX is 2147 MHz and the max the sensor can read is 1766 MHz and the sensor can't do negative frequencies
            .samples_per_second = (uint32_t) samples_per_second,
            .buffer_size = buffer_size,
            .gain = gain,
            .gain_mode = gain_mode,
            .threshold = threshold,
            .samples_per_signal = samples_per_signal,
            .signal_change_threshold = signal_change_threshold,
            .message_gap = message_gap,
            .close = close,
            .open = open,
            .tamper_open = tamper_open,
            .tamper_close = tamper_close,
            .alive = alive,
            .do_calibration = do_calibration,
            .max_message_size = max_message_size,
            .min_message_symbols = min_message_symbols,
            .background_noise_measure_time = background_noise_measure_time,
        };
        *settings = temp_rtlsdr; //settings was already NULL checked
        free(settingsArray);
        settingsArray = NULL;

    }
    if ( settingsArray != NULL ) {
        free(settingsArray);
    }
    return code;
}

/**
 * Loads the config settings from config.txt and sets the values
 * in the given config struct.
 * @param settings a pointer to an config struct with the loaded settings
 * @return 0 on success
 *         1 if the loadFile failed
 *         2 if the given config pointer is null
 *         3 if the copy from the loaded array to the struct fails
 */
int loadConfig( config *settings ) {
    int code = 0;
    char ***settingsArray = NULL; //2d array of strings
    settingsArray = loadFile(CONFIG_FILE_NAME);

    if ( settings == NULL ) { //if the pointer passed to the function was null
        code = 2;
    } else if ( settingsArray == NULL ) {//if loading the file failed
        code = 1;
    } else {

        char* message_board = MESSAGE_BOARD_DEF;
        int no_connected_devices_wait = NO_CONNECTED_DEVICES_WAIT_DEF;

        //no loops or arrays needed for just a few settings
        setStringSetting(&message_board, getStringSetting(&settingsArray, "message_board"), "message_board");
        setIntSetting(&no_connected_devices_wait, getIntSetting(&settingsArray, "no_connected_devices_wait"), "no_connected_devices_wait");

        char *copy = strdup(message_board);   // independent of settingsArray
        if (copy == NULL) {
            code = 3;
        } else {
            const config temp_config = {
                .message_board = copy,
                .no_connected_devices_wait = no_connected_devices_wait,
            };
            *settings = temp_config;
        }
    }

    if ( settingsArray != NULL ) {
        free(settingsArray);
    }

    return code;
}


/**
 * Creates an array where index 0 is the number
 * of settings and the rest of the settings are stored
 * in a name-value pairing
 * @param filename The name of the file that the settings will be loaded from
 * @return a 2d array of strings (char***) where settings and values are paired.
 *          At any given index i arr[i][0] is the name of the setting
 *          and arr[i][1] is the value of the setting
 */
char ***loadFile(const char* filename) {
    size_t length = 0, rows = 2;
    int c;

    if (strlen(filename) >= MAX_SETTING_LENGTH) return NULL; //don't accept a file name that is too long

    char fileExtension[MAX_SETTING_LENGTH + 4];
    sprintf(fileExtension, "%s.txt", filename); //add .txt to the filename

    FILE *f = NULL;
    f = fopen(fileExtension, "r");
    if ( f == NULL ) {
        perror("file pointer is null");
        return NULL;
    }



    //calculate length and rows for the malloc
    while ((c = fgetc(f)) != EOF) {
        length++;
        if (c == '\n') rows++;
    }
    rewind(f);

    const size_t stringsSize = 32 + length + 2 * rows;
    char ***output = malloc(rows * (sizeof(*output) + 2 * sizeof(**output))+ stringsSize + length + 1);
    if (output == NULL) { //malloc NULL check
        puts("LoadFile Malloc Failed");
        fclose(f);
        return NULL;
    }

    //temp storage to help with the final array
    char **pairs = (char **)(output + rows);
    char *strings = (char *)(pairs + 2 * rows);
    char *text = strings + stringsSize;

    const size_t count = fread(text, 1, length, f);
    const int readError = ferror(f);
    fclose(f);
    if (readError) {
        perror("ferror in loadFile");
        free(output);
        return NULL;
    }

    text[count] = 0; //set last character to null
    for (size_t i = 0; i < count; i++) {
        if (text[i] == '\r') text[i] = '\n'; //replace returns with new lines
    }

    String_View rest = StringView(text); //the whole file
    sv_trim(&rest); //remove spaces from the start and end
    char *next = strings + 32; //first 32 bytes hold the count
    int n = 1;

    size_t remaining = stringsSize - 32;
    //for each row in the file
    for (size_t i = 1; i < rows; i++) {

        String_View value = sv_chop_by_delim(&rest, '\n'); //get the line
        sv_trim(&value); //remove spaces from start and end to prevent the delim from splitting in the wrong place
        String_View name = sv_chop_by_delim(&value, ' '); //split into 2
        sv_trim(&name); //remove spaces from the start and end of name for later comparison
        sv_trim(&value); //remove spaces from the start and end for later transformation

        if ( svToBuffer(&name, next, remaining) > 0 ) return NULL; //if the transfer to the buffer fails

        if (next[0] != '\0') { //skip blank lines

            //set value
            output[n] = &pairs[2 * n];
            output[n][0] = next;
            size_t tempLen = strlen(next) + 1;
            next += tempLen;
            remaining -= tempLen;

            //set name
            svToBuffer(&value, next, remaining);
            output[n][1] = next;
            tempLen = strlen(next) + 1;
            next += tempLen;
            remaining -= tempLen;
            n++;
        }
    }

    snprintf(strings, 32,  "%d", n - 1);
    output[0] = pairs;
    output[0][0] = strings;
    output[0][1] = strings + strlen(strings);
    return output;
}

/**
 * Checks the given array for a matching setting and returns the value of the setting.
 * This function assumes that the setting is an integer.
 * @param arr A pointer to a 2d array of strings (char***)
 * @param setting The name of the setting we are searching for
 * @return the value of the setting or -1 if the setting was not found
 */
int getIntSetting( char**** arr, const char* setting ) {
    const size_t length = strtoul(*arr[0][0], NULL, 10);

    //for each setting pair
    for ( size_t i = 1; i <= length; i++ ) {

        //if the given name and the current setting name match
        if (strcmp((*arr)[i][0], setting ) == 0) {
            char *endPtr;
            const char *value_string = (*arr)[i][1];
            const long value = strtol(value_string, &endPtr, 10);

            if (endPtr == value_string) return -1; // no number found
            while ( isspace( (unsigned char) *endPtr) ) endPtr++; //while the last char is a space move the end forwards

            return *endPtr == '\0' ? (int) value : -1; //the value or -1 if the end isn't the end of a string
        }
    }
    return -1; //no match found
}

/**
 * Sets the given setting to the given value and prints a success message
 * unless the passed value is -1 then it prints a corresponding error message.
 * Assumes that the value and the setting pointer are ints.
 * @param setting A pointer to the setting to be changed
 * @param value The value that the setting will be set to
 * @param setting_name The name of the setting to be changed
 */
void setIntSetting(int* setting, const int value, const char* setting_name) {
    if ( value == -1 ) {
        //we can use *setting as the default because we already set all of the values to default before loading files
        printf("Value not found for %s. Proceeding with the default (%d).\n", setting_name, *setting);
    } else {
        *setting = value;
        printf("Loaded setting: %s = %d\n", setting_name, value);
    }
}

/**
 * Checks the given array for a matching setting and returns the value of the setting.
 * This function assumes that the setting is an double.
 * @param arr A pointer to a 2d array of strings (char***)
 * @param setting The name of the setting we are searching for
 * @return the value of the setting or -1 if the setting was not found
 */
double getDoubleSetting(char**** arr, const char* setting) {
    const size_t length = strtoul(*arr[0][0], NULL, 10);

    //for each setting pair
    for ( size_t i = 1; i <= length; i++ ) {

        //if the given name and the current setting name match
        if (strcmp((*arr)[i][0], setting ) == 0) {
            char *endPtr;
            const char *value_string = (*arr)[i][1];
            const double value = strtod(value_string, &endPtr);

            if (endPtr == value_string) return -1; //string has no length
            while (isspace((unsigned char)*endPtr)) endPtr++; //while the last char is a space move the end forwards
            return *endPtr == '\0' ? value : -1; //the value or -1 if the end isn't the end of a string
        }
    }

    return -1; //no match found
}

/**
 * Sets the given setting to the given value and prints a success message
 * unless the passed value is -1 then it prints a corresponding error message.
 * Assumes that the value and the setting pointer are doubles.
 * @param setting A pointer to the setting to be changed
 * @param value The value that the setting will be set to
 * @param setting_name The name of the setting to be changed
 */
void setDoubleSetting(double* setting, const double value, const char* setting_name) {
    if ( value == -1 ) {
        //we can use *setting as the default because we already set all of the values to default before loading files
        printf("Value not found for %s. Proceeding with the default (%f).\n", setting_name, *setting);
    } else {
        *setting = value; //narrowing is ok because the setting is never more than 0.00001 accurate
        printf("Loaded setting: %s = %f\n", setting_name, value);
    }
}

/**
 * Checks the given array for a matching setting and returns the value of the setting.
 * This function assumes that the setting is an string.
 * @param arr A pointer to a 2d array of strings (char***)
 * @param setting The name of the setting we are searching for
 * @return The value that matches the found setting or 0 if no setting matches
 */
char* getStringSetting( char**** arr, const char* setting) {
    const size_t length = strtoul(*arr[0][0], NULL, 10);

    //for each setting pair
    for ( size_t i = 1; i <= length; i++ ) {
        if (strcmp((*arr)[i][0], setting ) == 0) {
            return (*arr)[i][1];
        }
    }
    return 0;
}

/**
 * Sets the given setting to the given value and prints a success message
 * unless the passed value is 0 then it prints a corresponding error message.
 * @param setting A pointer to the setting to be changed
 * @param value The value that the setting will be set to
 * @param setting_name The name of the setting to be changed
 */
void setStringSetting( char** setting, char* value, const char* setting_name) {
    if ( value == 0 ) {
        //we can use *setting as the default because we already set all of the values to default before loading files
        printf("Value not found for %s. Proceeding with the default (%s).\n", setting_name, *setting);
    } else {
        *setting = value;
        printf("Loaded setting: %s = %s\n", setting_name, value);
    }
}

