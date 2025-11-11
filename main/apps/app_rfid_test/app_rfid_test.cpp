/**
 * @file app_rfid_test.cpp
 * @author Forairaaaaa
 * @brief 
 * @version 0.1
 * @date 2023-08-04
 * 
 * @copyright Copyright (c) 2023
 * 
 */
#include "app_rfid_test.h"
#include <esp_log.h>
#include "../common_define.h"
#include "driver/rc522_i2c.h"


#define RFID_I2C_PORT I2C_NUM_0
#define RFID_I2C_ADDRESS 0x28
#define RFID_I2C_SDA_GPIO GPIO_NUM_13
#define RFID_I2C_SCL_GPIO GPIO_NUM_15


using namespace MOONCAKE::USER_APP;



void RFID_Test::_rfid_event_handler(void* arg, esp_event_base_t base, int32_t event_id, void* event_data)
{
    if (event_id == RC522_EVENT_PICC_STATE_CHANGED)
    {
        /* Get event data */
        rc522_picc_state_changed_event_t* event = (rc522_picc_state_changed_event_t*) event_data;
        rc522_picc_t* picc = event->picc;
        
        /* Check if PICC is active (detected and selected) */
        if (picc->state == RC522_PICC_STATE_ACTIVE || picc->state == RC522_PICC_STATE_ACTIVE_H)
        {
            /* Convert UID to uint64_t for compatibility with old callback */
            uint64_t sn = 0;
            for (int i = 0; i < picc->uid.length && i < 8; i++)
            {
                sn |= ((uint64_t)picc->uid.value[i] << (i * 8));
            }
            
            /* Get App and hit callback */
            ((RFID_Test*)arg)->_callback_get_rfid_card(sn);
        }
    }
}


void RFID_Test::_rfid_init()
{
    _log("init rc522");

    esp_err_t ret;
    
    /* Create I2C driver for RC522 */
    rc522_i2c_config_t i2c_config = {
        .config = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = RFID_I2C_SDA_GPIO,
            .scl_io_num = RFID_I2C_SCL_GPIO,
            .sda_pullup_en = GPIO_PULLUP_ENABLE,
            .scl_pullup_en = GPIO_PULLUP_ENABLE,
            .master = {
                .clk_speed = 100000,
            },
            .clk_flags = 0,
        },
        .port = RFID_I2C_PORT,
        .device_address = RFID_I2C_ADDRESS,
        .rw_timeout_ms = 1000,
        .rst_io_num = GPIO_NUM_NC, // RST pin not connected
    };
    
    rc522_driver_handle_t driver;
    ret = rc522_i2c_create(&i2c_config, &driver);
    if (ret != ESP_OK)
    {
        ESP_LOGE("rfid", "Failed to create I2C driver: %s", esp_err_to_name(ret));
        return;
    }
    
    /* Install the driver */
    ret = rc522_driver_install(driver);
    if (ret != ESP_OK)
    {
        ESP_LOGE("rfid", "Failed to install driver: %s", esp_err_to_name(ret));
        return;
    }
    
    /* Create RC522 config */
    rc522_config_t config = {
        .driver = driver,
        .poll_interval_ms = 125,
        .task_stack_size = 4 * 1024,
        .task_priority = 4,
        .task_mutex = NULL,
    };
    
    /* Create handler */
    _data.rc522_handler = new rc522_handle_t;
    
    /* Init */
    ret = rc522_create(&config, _data.rc522_handler);
    if (ret != ESP_OK)
    {
        ESP_LOGE("rfid", "Failed to create RC522: %s", esp_err_to_name(ret));
        delete _data.rc522_handler;
        _data.rc522_handler = nullptr;
        return;
    }
    
    /* Set event handler (pass 'this' pointer as arg) */
    rc522_register_events(*_data.rc522_handler, RC522_EVENT_ANY, _rfid_event_handler, this);
    
    /* Start this shit */
    ret = rc522_start(*_data.rc522_handler);
    if (ret != ESP_OK)
    {
        ESP_LOGE("rfid", "Failed to start RC522: %s", esp_err_to_name(ret));
    }
    else
    {
        ESP_LOGI("rfid", "RC522 started successfully");
    }
}


void RFID_Test::_callback_get_rfid_card(const uint64_t& sn)
{
    _log("Tag scanned (sn: %" PRIu64 ")", sn);

    /* Bi */
    _data.hal->buzz.tone(4000, 100);

    /* Updata page */
    _gui.renderPage(sn);
}


void RFID_Test::onSetup()
{
    // setAppName("RFID_Test");
    setAllowBgRunning(false);

    /* Copy default value */
    APP_RFID_TEST::Data_t default_data;
    _data = default_data;

    _data.hal = (HAL::HAL*)getUserData();
}


/* Life cycle */
void RFID_Test::onCreate()
{
    _log("onCreate");

    _rfid_init();
}


void RFID_Test::onRunning()
{
    // if (_data.hal->tp.isTouched())
    // {
    //     _data.hal->tp.update();
    //     printf("%d %d\n", _data.hal->tp.getTouchPointBuffer().x, _data.hal->tp.getTouchPointBuffer().y);
    // }

    /* If button pressed */
    if (!_data.hal->encoder.btn.read())
    {
        /* Hold until button release */
        while (!_data.hal->encoder.btn.read())
            delay(5);

        /* Bye */
        destroyApp();
    }
}


void RFID_Test::onDestroy()
{
    _log("onDestroy");

    /* Deinit RC522 */
    if (_data.rc522_handler != nullptr)
    {
        rc522_unregister_events(*_data.rc522_handler, RC522_EVENT_ANY, _rfid_event_handler);
        rc522_destroy(*_data.rc522_handler);

        /* Free */
        delete _data.rc522_handler;
        _data.rc522_handler = nullptr;
    }
}
