#include "printer_driver.h"
#include "tillo_logo.h"

HardwareSerial printer(2);

volatile bool printerBlocked = false;

// uint8_t control_parameter_command[] = {0x1B, 0x37, 0x0B, 0x82, 0x0A};
uint8_t control_parameter_command[] = {0x1B, 0x37, 0x0B, 0xB0, 0x04};
uint8_t bold_on_command[] = {0x1B, 0x45, 0x01};
uint8_t bold_off_command[] = {0x1B, 0x45, 0x00};
uint8_t feed_one_command[] = {0x1B, 0x64, 1};
uint8_t feed_four_command[] = {0x1B, 0x64, 4};
uint8_t font_medium_command[] = {0x1D, 0x21, 1};
uint8_t fontsize_default_command[] = {0x1D, 0x21, 0};
uint8_t jusify_center_command[] = {0x1B, 0x61, 1};
uint8_t justify_left_command[] = {0x1B, 0x61, 0};
uint8_t justify_right_command[] = {0x1B, 0x61, 2};
uint8_t out_status_command[] = {0x1B, 76, 1};
uint8_t reset_command[] = {0x1B, 0x40};
uint8_t disable_asb[] = {0x1D, 0x61, 0x00};
uint8_t dle_eot_4[] = {0x10, 0x04, 0x04}; // Real-time paper status query

void setupPrinter()
{
    printer.begin(9600, SERIAL_8N1, printerRxPin, printerTxPin);
    delay(300);
    printer.write(control_parameter_command, sizeof(control_parameter_command));
    
    // Explicitly disable ASB to prevent unsolicited bytes from corrupting synchronous reads
    printer.write(disable_asb, sizeof(disable_asb));
    printer.write(reset_command, sizeof(reset_command));
}

void printLogo()
{
    // ESC/POS print raster bit image command:
    // GS v 0 m xL xH yL yH d1...dk
    // 0x1D, 0x76, 0x30, 0, xL, xH, yL, yH
    uint16_t widthBytes = TILLO_LOGO_WIDTH / 8;
    uint16_t height = TILLO_LOGO_HEIGHT;

    uint8_t xL = widthBytes & 0xFF;
    uint8_t xH = (widthBytes >> 8) & 0xFF;
    uint8_t yL = height & 0xFF;
    uint8_t yH = (height >> 8) & 0xFF;

    uint8_t header[] = {0x1D, 0x76, 0x30, 0, xL, xH, yL, yH};

    // Center align the logo
    printer.write(jusify_center_command, sizeof(jusify_center_command));

    // Write command header
    printer.write(header, sizeof(header));

    // Write image data from PROGMEM
    for (uint32_t i = 0; i < widthBytes * height; i++)
    {
        printer.write(pgm_read_byte(&(TILLO_LOGO_DATA[i])));
    }

    // Newline to finish line print and add a small space below the logo
    printer.println();
    
    // Reset alignment to left
    printer.write(justify_left_command, sizeof(justify_left_command));
}

void printHeader(String date, String time, String billNo, String counterName, String userName)
{
    // Center alignment and bold for main canteen header
    printer.write(jusify_center_command, sizeof(jusify_center_command));
    printer.write(bold_on_command, sizeof(bold_on_command));
    printer.write(font_medium_command, sizeof(font_medium_command));
    printer.println(F("RIT SALES CANTEEN"));
    
    printer.write(fontsize_default_command, sizeof(fontsize_default_command));
    printer.println(counterName);
    
    // Turn bold OFF for details/items to reduce power consumption and avoid glitches
    printer.write(bold_off_command, sizeof(bold_off_command));
    
    printer.printf("BILL NO: %s\n", billNo.c_str());
    printer.printf("%s %s\n", date.c_str(), time.c_str());
    if (!userName.isEmpty())
    {
        printer.printf("Ordered by: %s\n", userName.c_str());
    }
    
    printer.write(justify_left_command, sizeof(justify_left_command));
    printer.println(F("- - - - - - - - - - - - - - - -"));
    printer.println(F("ITEM                 QTY  AMOUNT"));
    printer.println(F("- - - - - - - - - - - - - - - -"));
}

void printItem(String name, int quantity, double price, double total)
{
    printer.write(justify_left_command, sizeof(justify_left_command));
    printer.println(name);
    
    // Align qty/price and total beautifully to fit 32 columns:
    // Left side: "   %d x %.2f"
    // Right side: "%.2f"
    char qtyPriceBuf[24];
    snprintf(qtyPriceBuf, sizeof(qtyPriceBuf), "   %d x %.2f", quantity, price);
    String qtyPriceStr = String(qtyPriceBuf);
    
    char totalBuf[16];
    snprintf(totalBuf, sizeof(totalBuf), "%.2f", total);
    String totalStr = String(totalBuf);
    
    int spacesNeeded = 32 - qtyPriceStr.length() - totalStr.length();
    if (spacesNeeded < 1) spacesNeeded = 1;
    
    String line = qtyPriceStr;
    for (int i = 0; i < spacesNeeded; i++)
    {
        line += " ";
    }
    line += totalStr;
    
    printer.println(line);
}

void printFooter(double grandTotal, int itemCount, int quantityCount)
{
    printer.write(justify_left_command, sizeof(justify_left_command));
    printer.println(F("- - - - - - - - - - - - - - - -"));
    printer.printf("ITEM: %d  QTY: %d\n", itemCount, quantityCount);
    printer.println(F("- - - - - - - - - - - - - - - -"));
    
    printer.write(bold_on_command, sizeof(bold_on_command));
    printer.printf("GRAND TOTAL: %.2f\n", grandTotal);
    printer.write(bold_off_command, sizeof(bold_off_command));
    
    printer.write(feed_four_command, sizeof(feed_four_command));
}

bool isPaperNearEnd()
{
    return noPaper();
}

bool isPaperOut()
{
    return noPaper();
}

bool noPaper()
{
    // Clear RX buffer
    while (printer.available())
    {
        printer.read();
    }
    
    // Request real-time continuous paper sensor status (DLE EOT 4)
    printer.write(dle_eot_4, sizeof(dle_eot_4));
    
    // Wait up to 150ms for the 1-byte response
    unsigned long start = millis();
    while (printer.available() < 1 && (millis() - start < 150))
    {
        yield();
    }
    
    if (printer.available())
    {
        byte status = 0x00;
        // Read the most recent status byte
        while (printer.available())
        {
            status = printer.read();
            delay(2);
        }
        Serial.printf("DLE EOT 4 Paper Status: 0x%02X\n", status);
        
        // DLE EOT 4 response:
        // Bit 5,6: 11 if roll paper end sensor detects paper not present.
        // Bit 2,3: 11 if roll paper near-end sensor detects paper not present.
        if ((status & 0x60) == 0x60 || (status & 0x0C) == 0x0C)
        {
            printer.write(reset_command, sizeof(reset_command)); // Flush buffer to drop order
            return true; // Paper is OUT
        }
        else
        {
            return false; // Paper is OK (typically 0x12)
        }
    }
    
    // Default to true (paper out / printer offline) if printer does not respond
    // This strictly prevents the device from buffering print data to a dead printer
    printer.write(reset_command, sizeof(reset_command)); // Flush buffer
    return true;
}

void printDemoTest()
{
    printHeader("test-date", "test-time", "test-billno", "test-counter");
    printItem("test-item", 1, 00, 00);
    printFooter(00, 1, 1);
}