---
# Landing page
---
# TVMG Project Documentation
Welcome to the documentation for the ThermaV Monitoring Gadget, software to monitor the behaviour of series 3 or 4 versions of the LG R32 ThermaV monobloc heatpump.

## Author's Note
This project is the result of a three-year journey that began with a subpar LG Therma V installation. Faced with high energy bills and poor home comfort, it was nearly impossible to diagnose the system's inefficiencies without deeper technical insight.

Born out of necessity during the post-pandemic chip shortages, this cost-conscious monitoring tool was developed to bridge that data gap. The insights gained were transformative, allowing for a targeted redesign of the system's pipework. Today, the system operates at high efficiency, providing a consistently comfortable home. By open-sourcing this project, I hope to empower other LG homeowners to take control of their systems and achieve the same results.

By design this is not a heat pump controller.  It does not write to LG registers, it merely reads them.

P. Walton, April 2026

## System Overview

The heart of this software project is to collect information from an LG R32 Monobloc heat pump in order to provide homeowners greater insight into the operation of their system. Data is collected by reading the LG's Modbus interface using this software running on a suitable microcontroller.

This monitoring system can also obtain data from the following sources:
- Some Shelly electrical power consumption meters
- PZEM-016 electrical power consumption meters
- OpenWeather API for local temperature data
- DS18B20 temperature probes (requires additional hardware)
- Grundfos UPS3 recirculator pump as part of a "poor man's heat meter" (requires additional hardware)

The data is collected every 30s and can be sent to a private account on [emoncms.org](https://emoncms.org/){:target="_blank" rel="noopener noreferrer"} where the data can be visualised in charts, added to dashboards and used in the heatpump application on that site.  Once the data is in the cloud then the historical data can be easily navigated in the site's charts.

The device software can be configured to send a daily email to the homeowner, and that will show the LG events that have been detected, for example when the compressor starts or stops, the current temperatures, defrosts etc.  This event log is also available from the user interface provided by the device and viewed in a local web browser.  This is a significant enhancement over the data logging feature that is available from the LG's remote controller.

## Requirements

There are of course some basic requirements in order to use this software.
- A suitable controller.  The [Waveshare Industrial Relay](https://www.waveshare.com/esp32-s3-relay-1ch.htm){:target="_blank" rel="noopener noreferrer"} is recommended, and pre-built binary images are available for that device.  The device can automatically update to the latest software when available, or the homeowner can initiate an update via the web browser interface.
- A 2 wire connection between the controller and the LG outdoor unit.  Outdoor-rated CAT5 or CAT6 cable should be used for this connectivity. A 120 ohm resistor may be required between the LG's modbus terminals (given the low bitrate of the Modbus communication, and relatively short cable length, less than 50m, then a termination resistor is usually unnecessary).
- The LG outdoor unit requires two DIP switches to be set to a specific position.
- The controller requires a power supply.  A USB charger and type-C connector can be used.
- The device requires a good 2.4 GHz WiFi connection, and it is recommended that the home router assigns the same IP address to it.
- A computer to one-time flash the initial image to the controller via USB (using the [Web Flasher]({{ '/docs/install/flash/' | relative_url }})).
- A computer/phone/tablet that can connect to the device's 2.4 GHz WiFi Access Point to perform initial configuration.
- An email account that can be configured to send and receive emails.  GMail for example can be used for such purposes.

It is highly recommended that an emoncms account is provided so data can be sent to the account data 'feeds'.  The current cost of a single feed is £1 (+ VAT) per annum, subject of course to [emoncms.org](https://emoncms.org/){:target="_blank" rel="noopener noreferrer"} pricing.  It may be possible to use a self-hosted emoncms account but this cannot be guaranteed.  The homeowner can of course decide which data items should be sent to the cloud.

For a more comprehensive monitoring solution then the homeowner should obtain the [Shelly Plus Add On](https://www.shelly.com/products/shelly-plus-add-on){:target="_blank" rel="noopener noreferrer"} which requires a compatible Shelly power meter such as the [Shelly EM Gen3](https://shellystore.co.uk/product/shelly-em-gen3/){:target="_blank" rel="noopener noreferrer"}.  (Note that other Shelly devices can host the add-on accessory).  The power meter can be used to obtain electrical power consumption information, such as that consumed by the heat pump.  The add-on accessory provides connectivity for DS18B20 temperature probes.  Note that these DS18B20 are readily available but are typically using poorly performing copies of the AnalogDevices (Maxim) silicon - [OpenEnergy Monitor shop](https://shop.openenergymonitor.com/){:target="_blank" rel="noopener noreferrer"} usually have genuine parts in stock.  

With a complete setup then the homeowner would have access to the following:
- Current LG operating mode, Fixed Heating, AI (and offset) or DHW
- LG temperatures - heating target, flow, return, outdoor, DHW target, DHW
- Advanced data (such as silent mode, compressor speed, refrigerant temperatures etc)
- Power Consumption
- External temperatures - such as independent flow & return for the heat pump and heating side (for example the temperatures recorded in a 4-pipe buffer configuration).

The series 4 models also provide flow rate information.  With this data then a series 4 homeowner can:
- obtain flow rate
- estimate thermal power generated
- estimate COP

**A Note on COP & Accuracy**

**Thermal power generation, and therefore COP, depends on the quality of data being recorded.**  If anti-freeze mixture is in use then the specific heat capacity of the fluid also has to be estimated and this introduces more inaccuracy.  Therefore the COP can only be a guide and cannot be used in place of a fully certified heat meter solution.  But it is useful to compare changes in efficiency when the homeowner adjusts settings, such as moving from fixed heating mode to weather compensation.

**Safety Note:** The homeowner should of course take every precaution when installing any electrical equipment.

## Features

The benefit of monitoring the system is that sub-optimal behaviour can be more readily seen, not simply from having expensive electricity bills. Monitoring shows the effects of changes much quicker than can otherwise be seen. It facilitates change - can settings be modified to reduce cycling for example, what impact does a change have ?  Ultimately a howeowner wants the most cost effective system that meets their heating and hot water needs.  Cost efficiency may not mean that the system needs to have the most efficient behaviour, due to the impact of time of day tariffs, battery load shifting etc.  But generally the more efficient the heat pump is running the howewoner will enjoy more comfort for less cost than a less efficient system.

[Features]({{ '/docs/features/features/' | relative_url }})

## Developers

A developer can use this software and modify accordingly, taking into account the licensing of this project and the associated open source packages.  More documentation will be provided as time permits.

## Next Steps

This may appear daunting, especially to non-technical individuals.  But it is enlightening  to monitor the LG in realtime, with detailed charts.  The operation of your system may then be a pleasant surprise or a bit of a shock.

[Installation Instructions]({{ '/docs/install/installation/' | relative_url }})
