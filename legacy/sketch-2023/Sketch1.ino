#include "AlphaDisplay.h"
#include "BluetoothA2DPSink.h"
#include "AudioTools.h"

#include <arduinoFFT.h>


#include "esp_timer.h"

// Audio Settings
#define I2S_DOUT    15
#define I2S_BCLK    5
#define I2S_LRC     4

BluetoothA2DPSink a2dp_sink;
I2SStream i2s;




//ESP32
#define AD_DI 19
#define AD_CLK 21
#define AD_STR 22
#define AD_OE 23

#define pwm 25

AlphaDisplay display(AD_DI, AD_CLK, AD_STR, AD_OE);

//QT Py ESP32-C3
//#define AD_DI 7
//#define AD_CLK 10
//#define AD_STR 4
//#define AD_OE 3

// FFT Settings
#define NUM_BANDS 16
#define SAMPLES 1024
#define SAMPLING_FREQUENCY 44100

#define BRIGHTNESS 100

#define DEVICE_NAME "ThingPulse"

float amplitude = 1000.0;

//int32_t peak[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
byte peak[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };              // The length of these arrays must be >= NUM_BANDS
int oldBarHeights[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };
int bandValues[] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0 };
double vReal[SAMPLES];
double vImag[SAMPLES];
arduinoFFT FFT = arduinoFFT(vReal, vImag, SAMPLES, SAMPLING_FREQUENCY);

double brightness = 0.25;

QueueHandle_t queue;

int16_t sample_l_int;
int16_t sample_r_int;

int visualizationCounter = 0;
int32_t lastVisualizationUpdate = 0;


struct __attribute__((__packed__))metaData
{
    char* title;
    char* artist;
    char* album;
    char* genre;
};

metaData md;
TaskHandle_t taskScrollTitle = NULL;
TaskHandle_t taskScrollArtist = NULL;
TaskHandle_t taskScrollAlbum = NULL;

char title[100];
char artist[100];
char album[100];

bool audioStateStarted = false;


void renderFFT(void* parameter) {
    int item = 0;
    for (;;) {
        if (uxQueueMessagesWaiting(queue) > 0) {

            // Compute FFT
            FFT.DCRemoval();
            FFT.Windowing(FFT_WIN_TYP_HAMMING, FFT_FORWARD);
            FFT.Compute(FFT_FORWARD);
            FFT.ComplexToMagnitude();

            // Reset bandValues[]
            for (int i = 0; i < NUM_BANDS; i++) {
                bandValues[i] = 0;
            }

            // Analyse FFT results
            for (int i = 2; i < (SAMPLES / 2); i++) {       // Don't use sample 0 and only first SAMPLES/2 are usable. Each array element represents a frequency bin and its value the amplitude.
                if (vReal[i] > 2000) {                    // Add a crude noise filter

                    /*8 bands, 12kHz top band
                      if (i<=3 )           bandValues[0]  += (int)vReal[i];
                      if (i>3   && i<=6  ) bandValues[1]  += (int)vReal[i];
                      if (i>6   && i<=13 ) bandValues[2]  += (int)vReal[i];
                      if (i>13  && i<=27 ) bandValues[3]  += (int)vReal[i];
                      if (i>27  && i<=55 ) bandValues[4]  += (int)vReal[i];
                      if (i>55  && i<=112) bandValues[5]  += (int)vReal[i];
                      if (i>112 && i<=229) bandValues[6]  += (int)vReal[i];
                      if (i>229          ) bandValues[7]  += (int)vReal[i];*/

                      //16 bands, 12kHz top band
                    if (i <= 2)           bandValues[0] += (int)vReal[i];
                    if (i > 2 && i <= 3) bandValues[1] += (int)vReal[i];
                    if (i > 3 && i <= 5) bandValues[2] += (int)vReal[i];
                    if (i > 5 && i <= 7) bandValues[3] += (int)vReal[i];
                    if (i > 7 && i <= 9) bandValues[4] += (int)vReal[i];
                    if (i > 9 && i <= 13) bandValues[5] += (int)vReal[i];
                    if (i > 13 && i <= 18) bandValues[6] += (int)vReal[i];
                    if (i > 18 && i <= 25) bandValues[7] += (int)vReal[i];
                    if (i > 25 && i <= 36) bandValues[8] += (int)vReal[i];
                    if (i > 36 && i <= 50) bandValues[9] += (int)vReal[i];
                    if (i > 50 && i <= 69) bandValues[10] += (int)vReal[i];
                    if (i > 69 && i <= 97) bandValues[11] += (int)vReal[i];
                    if (i > 97 && i <= 135) bandValues[12] += (int)vReal[i];
                    if (i > 135 && i <= 189) bandValues[13] += (int)vReal[i];
                    if (i > 189 && i <= 264) bandValues[14] += (int)vReal[i];
                    if (i > 264) bandValues[15] += (int)vReal[i];
                }
            }

            // Release handle
            xQueueReceive(queue, &item, 0);

            uint8_t intensity;  

            
            display.clearBands();

            for (byte band = 0; band < NUM_BANDS; band++)
            {          
                // Process the FFT data into bar heights
                intensity = bandValues[band] / 1000; //15000
                intensity = constrain(intensity, 0, 200);
                intensity = map(intensity, 0, 200, 0, 14);
                if (intensity > 14) intensity = 14;

                /*Serial.print("band: ");
                Serial.print(band);
                Serial.print(", raw band-value: ");
                Serial.print(bandValues[band]);
                Serial.print(", intensity: ");
                Serial.println(intensity);*/
                
                display.drawBand(band, intensity, true);
            }

            display.display();
        }
    }
}

void avrc_metadata_callback(uint8_t data1, const uint8_t* data2) {    
    if (data1 == 1 && *data2 > 0)
    {
        sprintf(title, "%s", data2);
        strcat(title, " ");
        strupr(title);

        //Serial.println("START SCRLL TITLE");
        if (!audioStateStarted)
        startTaskScrollTitle();
    }
    else if (data1 == 1 && *data2 == 0)
    {
        Serial.println("STOP SCRLL TITLE");
        stopTaskScrollTitle();
    }

    if (data1 == 2 && *data2 > 0)
    {
        sprintf(artist, "%s", data2);
        strcat(artist, " ");
        strupr(artist);

        //Serial.println("START SCRLL ARTIST");
        if (!audioStateStarted)
        startTaskScrollArtist();
    }
    else if (data1 == 2 && *data2 == 0)
    {
        Serial.println("STOP SCRLL ARTIST");
        stopTaskScrollArtist();
    }

    if (data1 == 4 && *data2 > 0)
    {
        sprintf(album, "%s", data2);
        strcat(album, " ");
        strupr(album);

        //Serial.println("START SCRLL ALBUM");
        if (!audioStateStarted)
        startTaskScrollAlbum();
    }
    else if (data1 == 4 && *data2 == 0)
    {
        Serial.println("STOP SCRLL ALBUM");
        stopTaskScrollAlbum();
    }
        
    if (!audioStateStarted)
        showConnectionScreen();
    Serial.printf("AVRC metadata rsp: attribute id 0x%x, %s\n", data1, data2);
}

void startTaskScrollTitle()
{
    display.clearRow(0);
    display.clearRow(3);
    display.clearRow(4);
    display.display();

    if (taskScrollTitle == NULL)
    {
        xTaskCreatePinnedToCore(scrollTitle, "titlescroll", 8192, NULL, 0, &taskScrollTitle, 0);
    }
}

void startTaskScrollArtist()
{
    display.clearRow(1);
    display.clearRow(3);
    display.clearRow(4);
    display.display();

    if (taskScrollArtist == NULL)
    {
        xTaskCreatePinnedToCore(scrollArtist, "artistscroll", 8192, NULL, 0, &taskScrollArtist, 0);
    }
}

void startTaskScrollAlbum()
{
    display.clearRow(2);
    display.clearRow(3);
    display.clearRow(4);
    display.display();

    if (taskScrollAlbum == NULL)
    {
        xTaskCreatePinnedToCore(scrollAlbum, "albumscroll", 8192, NULL, 0, &taskScrollAlbum, 0);
    }
}

void stopTaskScrollTitle()
{
    if (taskScrollTitle != NULL)
    {
        vTaskDelete(taskScrollTitle);
        taskScrollTitle = NULL;
        display.clearRow(0);
        display.display();
    }
}

void stopTaskScrollArtist()
{
    if (taskScrollArtist != NULL)
    {
        vTaskDelete(taskScrollArtist);
        taskScrollArtist = NULL;
        display.clearRow(1);
        display.display();
    }
}

void stopTaskScrollAlbum()
{
    if (taskScrollAlbum != NULL)
    {
        vTaskDelete(taskScrollAlbum);
        taskScrollAlbum = NULL;
        display.clearRow(2);
        display.display();
    }
}

void connection_state_changed(esp_a2d_connection_state_t state, void*) {
         
    stopTaskScrollTitle();
    stopTaskScrollArtist();
    stopTaskScrollAlbum();    

    if (state == ESP_A2D_CONNECTION_STATE_CONNECTED)
    {
        showConnectionScreen();
    }
    else if (state == ESP_A2D_CONNECTION_STATE_DISCONNECTED)
    {
        showDisconnectionScreen();
    }

    Serial.println(a2dp_sink.to_str(state));
}



void audio_state_changed(esp_a2d_audio_state_t state, void *){
    Serial.printf("audio state: %d", state);
    Serial.println(a2dp_sink.to_str(state));

    //Give task on Core 1 time to finish.
    vTaskDelay(300); 

    display.clearDisplay();
    

    if (state == ESP_A2D_AUDIO_STATE_REMOTE_SUSPEND)
    {
        Serial.println("suspended...");
        startTaskScrollTitle();
        startTaskScrollArtist();
        startTaskScrollAlbum();

        audioStateStarted = false;
    }
    else if (state == ESP_A2D_AUDIO_STATE_STARTED)
    {
        Serial.println("started...");
        stopTaskScrollTitle();
        stopTaskScrollArtist();
        stopTaskScrollAlbum();

        //display.clearDisplay(); not working as expected??!!
        display.clearRow(0);
        display.clearRow(1);
        display.clearRow(2);
        display.clearRow(3);
        display.clearRow(4);
        display.display();

        audioStateStarted = true;
    }


}

void audio_data_callback(const uint8_t* data, uint32_t len) {       
    //Serial.println(*(data));
    //&& *data > 0
    int item = 0;
    // Only prepare new samples if the queue is empty
    if (uxQueueMessagesWaiting(queue) == 0 ) {
        stopTaskScrollTitle();
        stopTaskScrollArtist();
        stopTaskScrollAlbum();     

        // log_e("Queue is empty, adding new item");
        int byteOffset = 0;
        for (int i = 0; i < SAMPLES; i++) {
            sample_l_int = (int16_t)(((*(data + byteOffset + 1) << 8) | *(data + byteOffset)));
            sample_r_int = (int16_t)(((*(data + byteOffset + 3) << 8) | *(data + byteOffset + 2)));
            vReal[i] = (sample_l_int + sample_r_int) / 2.0f;
            vImag[i] = 0;
            byteOffset = byteOffset + 4;
        }

        // Tell the task in core 1 that the processing can start
        xQueueSend(queue, &item, portMAX_DELAY);
    }
}

void showConnectionScreen()
{
    display.clearDisplay();
    display.writeRow("*  CONNECTION  *", 0, 0);
    display.writeRow("*  SUCCESSFUL  *", 1, 0);
    display.writeRow("* ------------ *", 2, 0);
    display.writeRow("*   READY TO   *", 3, 0);
    display.writeRow("*     PLAY     *", 4, 0);

    display.display();
}

void showDisconnectionScreen()
{
    display.clearDisplay();
    display.writeRow("*  CONNECTION  *", 0, 0);
    display.writeRow("*     LOST     *", 1, 0);
    display.writeRow("* ------------ *", 2, 0);
    display.writeRow("*    TRY TO    *", 3, 0);
    display.writeRow("*  RECONNECT...  *", 4, 0);

    display.display();

    delay(3000);
    showBluetoothConnectMessage();
}

void showWelcomeScreen()
{
    display.clearDisplay();
    display.writeRow("* ALPHADISPLAY *", 0, 0);
    display.writeRow("* ------------ *", 1, 0);
    display.writeRow("* (c) J.R.W. 2023 *", 2, 0);
    display.writeRow("* BT-STACK 2.00 *", 3, 0);
    display.writeRow("* FIRMWARE 3.00 *", 4, 0);

    display.display();
    delay(3000);

    for (int i = 4; i >= 0; i--)
    {
        display.writeRow("* ALPHADISPLAY *", i - 4, 0);
        display.writeRow("* ------------ *", i - 3, 0);
        display.writeRow("* (c) J.R.W. 2023 *", i - 2, 0);
        display.writeRow("* BT-STACK 2.00 *", i - 1, 0);
        display.writeRow("* FIRMWARE 3.00 *", i, 0);

        display.clearRow(i + 1);
        display.display();
        delay(300);
    }

    display.clearDisplay();
}

void showBluetoothConnectMessage()
{
    display.writeRow("* CONNECT YOUR *", 0, 0);
    display.writeRow("* DEVICE USING *", 1, 0);
    display.writeRow("* BLUETOOTH........*", 2, 0);
    display.writeRow("* ------------ *", 3, 0);
    display.writeRow("* WAITING............*", 4, 0);

    display.display();
}




void setup() {   
    Serial.begin(115200);
    display.begin();
   
    showWelcomeScreen();
    showBluetoothConnectMessage();

    // The queue is used for communication between A2DP callback and the FFT processor
    queue = xQueueCreate(1, sizeof(int));
    if (queue == NULL) {
        log_i("Error creating the A2DP->FFT queue");
    }

    // This task will process the data acquired by the Bluetooth audio stream
    xTaskCreatePinnedToCore(renderFFT,      // Function that should be called
        "FFT Renderer", // Name of the task (for debugging)
        10000,          // Stack size (bytes)
        NULL,           // Parameter to pass
        1,              // Task priority
        NULL,           // Task handle
        1               // Core you want to run the task on (0 or 1)
    );


    //bluetooth stuff
    static const i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate = 44100, // corrected by info from bluetooth
        .bits_per_sample = (i2s_bits_per_sample_t)16, /* the DAC module will only take the 8bits from MSB */
        .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
        .communication_format = (i2s_comm_format_t)(i2s_comm_format_t)I2S_COMM_FORMAT_STAND_MSB, //(I2S_COMM_FORMAT_I2S | I2S_COMM_FORMAT_I2S_LSB),
        .intr_alloc_flags = 0, // default interrupt priority
        .dma_buf_count = 16,
        .dma_buf_len = 128,
        .use_apll = false,
        .tx_desc_auto_clear = true // avoiding noise in case of data unavailability    
    };

    static const i2s_pin_config_t pin_config = { .bck_io_num = I2S_BCLK,
                                                .ws_io_num = I2S_LRC,
                                                .data_out_num = I2S_DOUT,
                                                .data_in_num = I2S_PIN_NO_CHANGE };

    a2dp_sink.set_pin_config(pin_config);
    a2dp_sink.set_i2s_config(i2s_config);

    a2dp_sink.set_stream_reader(audio_data_callback);
    a2dp_sink.set_on_connection_state_changed(connection_state_changed);
    a2dp_sink.set_on_audio_state_changed(audio_state_changed);
    a2dp_sink.set_avrc_metadata_callback(avrc_metadata_callback);
    a2dp_sink.set_avrc_metadata_attribute_mask(ESP_AVRC_MD_ATTR_TITLE 
        | ESP_AVRC_MD_ATTR_ARTIST 
        | ESP_AVRC_MD_ATTR_ALBUM 
        | ESP_AVRC_MD_ATTR_GENRE 
        | ESP_AVRC_MD_ATTR_PLAYING_TIME);

    // Start Bluetooth Audio Receiver
    a2dp_sink.set_auto_reconnect(false);
    a2dp_sink.start("Alphadisplay");
}

//void displayFrame(bool show = true)
//{
//    writeSegment(0, 10, show);
//    writeSegment(0, 11, show);
//    writeSegment(0, 15, show);
//    writeSegment(1, 15, show);
//    writeSegment(2, 15, show);
//    writeSegment(3, 15, show);
//    writeSegment(4, 15, show);
//    writeSegment(5, 15, show);
//    writeSegment(6, 15, show);
//    writeSegment(7, 15, show);
//    writeSegment(8, 15, show);
//    writeSegment(9, 15, show);
//    writeSegment(10, 15, show);
//    writeSegment(11, 15, show);
//    writeSegment(12, 15, show);
//    writeSegment(13, 15, show);
//    writeSegment(14, 15, show);
//    writeSegment(15, 13, show);
//    writeSegment(15, 14, show);
//    writeSegment(15, 15, show);
//    
//    writeSegment(16, 10, show);
//    writeSegment(16, 11, show);
//    writeSegment(31, 13, show);
//    writeSegment(31, 14, show);
//
//    writeSegment(32, 10, show);
//    writeSegment(32, 11, show);
//    writeSegment(47, 13, show);
//    writeSegment(47, 14, show);
//
//    writeSegment(48, 10, show);
//    writeSegment(48, 11, show);
//    writeSegment(63, 13, show);
//    writeSegment(63, 14, show);
//
//    writeSegment(64, 10, show);
//    writeSegment(64, 11, show);
//    writeSegment(64, 12, show);
//    writeSegment(65, 12, show);
//    writeSegment(66, 12, show);
//    writeSegment(67, 12, show);
//    writeSegment(68, 12, show);
//    writeSegment(69, 12, show);
//    writeSegment(70, 12, show);
//    writeSegment(71, 12, show);
//    writeSegment(72, 12, show);
//    writeSegment(73, 12, show);
//    writeSegment(74, 12, show);
//    writeSegment(75, 12, show);
//    writeSegment(76, 12, show);
//    writeSegment(77, 12, show);
//    writeSegment(78, 12, show);
//    writeSegment(79, 12, show);
//    writeSegment(79, 13, show);
//    writeSegment(79, 14, show);
//}

void scrollTitle(void* pvParameters){        

    for (;;)
    {
        int len = strlen(title);

        display.writeRow(title, 0, 0);
        display.display();
        vTaskDelay(2000);       
        
        if (len > 16)
            for (int i = 0; i >= -len; i--)
            {
                display.writeRow(title, 0, i);
                vTaskDelay(300);

                display.display();
            }

        vTaskDelay(1);
    }        
}

void scrollArtist(void* pvParameters)
{ 
    for (;;)
    {
        int len = strlen(artist);

        display.writeRow(artist, 1, 0);
        display.display();
        vTaskDelay(2000);

        if (len > 16)
            for (int i = 0; i >= -len; i--)
            {
                display.writeRow(artist, 1, i);
                vTaskDelay(300);

                display.display();
            }

        vTaskDelay(1);
    }
}

void scrollAlbum(void* pvParameters)
{  
    for (;;)
    {
        int len = strlen(album);

        display.writeRow(album, 2, 0);
        display.display();
        vTaskDelay(2000);

        if (len > 16)
            for (int i = 0; i >= -len; i--)
            {
                display.writeRow(album, 2, i);
                vTaskDelay(300);

                display.display();
            }

        vTaskDelay(1);
    }
}

void loop() {
    vTaskDelete(NULL);    
}

