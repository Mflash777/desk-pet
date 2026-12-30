# Desk Pet board (ESP32-S3)

A carrier board for a 44-pin ESP32-S3 dev kit, with a 0.96" OLED face, six
color LEDs, two touch pads, a motion sensor socket, a buzzer and connectors for
a spool-weight sensor, I2C sensors and a printer's serial port.

## Before you order

1. Print `fit-check.pdf` at **100% scale** (not "fit to page"). The outline
   should measure 80 x 70 mm.
2. Lay your dev kit, OLED and motion sensor on it and check that the holes line up.
3. Your dev kit should have `3V3` and `GND` at opposite ends of the row that
   also carries pins 4, 5, 6 and 7.

## Order from JLCPCB

Upload `deskpet-jlcpcb.zip`. Settings: 2 layers, 80 x 70 mm, 1.6 mm thick, 1 oz
copper. Any color works. This orders the bare board; parts are in `BOM.csv`.

## Solder it

1. **Small parts on the front first.** Match the pin-1 dots on U1, U2 and the LEDs,
   and the stripe on D7.
2. **Check the OLED's pin order.** `GND VCC SCL SDA` needs no change. For
   `VCC GND SCL SDA`, cut the small link in both JP1 and JP2 and bridge the
   other side of each.
3. **Dev kit sockets go on the back.** Fit J1, then a socket in only **one** row of
   J2: the row nearer J1 for 22.86 mm kits, the farther row for 25.4 mm kits.
4. **Trim the pins** that stick out behind the board under the dev kit.
5. Before plugging anything in, check with a multimeter that 5V, 3V3 and GND are
   not connected to each other.

The dev kit's USB-C ports face the edge marked `USB-C SIDE`. Plugging it in the
wrong way round can damage it.

If the LEDs stay dark, the dev kit may not send USB power to its 5V pin. Bridge
its `IN-OUT` pad if it has one, or cut JP3's `5V` link and bridge the `3V` side.

## Load the starter sketch

1. Open `firmware/DeskPet/DeskPet.ino` in the Arduino IDE. It needs the esp32
   board package and no extra libraries.
2. Choose **ESP32S3 Dev Module** and your port. Use the dev kit's USB port marked
   `UART` or `COM`, so the Serial Monitor (115200 baud) works with default settings.
3. Upload, and keep your hands off the touch pads for the first second.

The Serial Monitor says whether the OLED and motion sensor were found. If a
touch pad reacts by itself or not at all, adjust `TOUCH_RATIO` near the top.
The spool-weight and printer connectors are not used by this sketch yet.

## Pins

| Part | GPIO |
|---|---|
| OLED, motion sensor, I2C connector | SDA 8, SCL 9 |
| Motion sensor interrupt | 11 |
| LEDs (WS2812B x 6) | 10 |
| Buzzer | 7 |
| Touch left / right | 12 / 4 |
| Spool weight (HX711) DT / SCK | 5 / 6 |
| Printer serial TX / RX | 17 / 18 |

The printer connector is labelled from this board's side: `TX` goes to the
printer's RX, and `RX` to its TX. It has no power pin. Check your printer
mainboard's pinout first.

Keep LED brightness at about 30% or less so the dev kit's USB supply copes.
