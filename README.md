# pcwol: สั่งเปิด PC จากระยะไกลด้วย ESP32-S3 และ iPhone

ระบบสั่งเปิดเครื่อง PC จากที่ไหนก็ได้ผ่านแอปบน iPhone โดยมี ESP32-S3 วางไว้ในวงแลนเดียวกับ PC
คอยรับคำสั่งจาก MQTT broker บน cloud แล้วส่ง Wake-on-LAN (magic packet) ไปปลุกเครื่อง
พร้อมแสดงสถานะ เปิด/ปิด ของเครื่องในแอป

**แอป:** https://mrtanapatngamwong.github.io/pcwol/

เปิดลิงก์แล้วจะเห็นแอปด้วยข้อมูลตัวอย่างทันที ส่วนการใช้งานจริงต้องกด **ตั้งค่า** แล้วใส่ที่อยู่ broker ชื่อผู้ใช้ และรหัสผ่านของตัวเอง

## ขอบเขตโปรเจค

**ทำ**
- เปิด PC ที่ต่อสาย LAN ด้วย Wake-on-LAN ได้ทั้งตอนมือถืออยู่ในและนอกเครือข่ายเดียวกัน
- แสดงสถานะ เปิด / ปิด / กำลังเปิด ของแต่ละเครื่อง (ESP32 ping เครื่องทุก 5 วินาที)
- รองรับหลายเครื่องในระบบเดียว เพิ่มเครื่องได้ที่ไฟล์ `devices.h`
- ESP32 จำ Wi-Fi ได้หลายเครือข่าย ย้ายระหว่างบ้านกับเราเตอร์ที่ใช้สาธิตได้โดยไม่ต้องอัปโหลดใหม่
- แอป PWA บน iPhone เพิ่มลงหน้าจอโฮมได้ ไม่ต้องผ่าน App Store
- MQTT broker บน cloud พร้อม TLS และ username/password
- ไม่ติดตั้งโปรแกรมใดๆ บน PC เป้าหมาย

**ไม่ทำ**
- ปิดเครื่องจากแอป (Wake-on-LAN เปิดเครื่องได้อย่างเดียว และโปรเจคไม่ติดตั้งโปรแกรมบนเครื่องเป้าหมาย)
- โน๊ตบุค และการต่อสายเข้าปุ่ม power บนเมนบอร์ด (ตัดออกหลังปรึกษากัน ให้ขอบเขตอยู่ที่ PC อย่างเดียว)
- การ login เข้า Windows จากระยะไกล
- แอป iOS แบบ native

## สถาปัตยกรรม

```
 iPhone (แอป PWA)                     MQTT broker บน cloud
 ใช้ 4G/5G หรือ Wi-Fi ที่ไหนก็ได้  ──wss:8084──▶  EMQX Serverless  ◀──mqtts:8883──┐
                                      (TLS + user/password)               │
                                                                         │
                                  ┌──────────── วงแลนเดียวกัน (เราเตอร์) ──┼──────────┐
                                  │                                      │          │
                                  │   PC ─── สาย LAN ─── [เราเตอร์] ─── Wi-Fi 2.4 GHz ─── ESP32-S3
                                  │    ▲                                            │
                                  │    └──── magic packet (UDP broadcast :9) ───────┤
                                  │    └──── ping (ICMP) ทุก 5 วินาที ──────────────┘
                                  └──────────────────────────────────────────────────┘
```

**ลำดับการสั่งเปิดเครื่อง**
1. ผู้ใช้กด **เปิดคอม** ในแอป → แอปส่ง `wake` ไปที่ `pcwol/<id>/cmd`
2. ESP32 ได้รับคำสั่งจาก broker → ส่ง magic packet แบบ broadcast ในวงแลน
3. การ์ดแลนของ PC ที่ปิดอยู่ได้รับ magic packet → PC บูต
4. ESP32 ping เครื่องเจอ → ส่ง `on` ไปที่ `pcwol/<id>/state` → แอปเปลี่ยนเป็น "เปิดอยู่"

ESP32 เป็นฝ่ายต่อออกไปหา broker เอง จึง**ไม่ต้องเปิดพอร์ตเราเตอร์** และใช้ได้แม้เน็ตไม่มี public IP

## อุปกรณ์และเทคโนโลยี

| ส่วน | ที่ใช้ |
|---|---|
| บอร์ด | ESP32-S3 DevKitC (พอร์ต UART ใช้ชิป CH343) |
| Firmware | C++ บน Arduino framework, PlatformIO, ไลบรารี PubSubClient |
| Broker | EMQX Serverless (แพ็กเกจฟรี), MQTT over TLS 8883, WebSocket over TLS 8084 |
| แอป | HTML + CSS + JavaScript, MQTT.js, PWA (manifest + service worker) |
| โฮสต์แอป | GitHub Pages |
| เครื่องเป้าหมาย | PC ที่การ์ดแลนบนเมนบอร์ดรองรับ Wake-on-LAN ต่อสาย LAN เข้าเราเตอร์ |

## โครงสร้างไฟล์

```
pcwol/
├── README.md                 รายงานโปรเจค (ไฟล์นี้)
├── MQTT-COMMANDS.md          สรุปคำสั่ง mosquitto สำหรับทดสอบ
├── index.html                แอป PWA (หน้าจอ + การเชื่อมต่อ MQTT)
├── manifest.webmanifest      ข้อมูลแอปสำหรับเพิ่มลงหน้าจอโฮม
├── sw.js                     service worker เก็บไฟล์แอปไว้ในเครื่อง
├── icon-180.png / icon-192.png / icon-512.png
└── firmware/                 โค้ด ESP32-S3 (PlatformIO)
    ├── platformio.ini        ตั้งค่าบอร์ดและไลบรารี
    └── src/
        ├── main.cpp          Wi-Fi หลายเครือข่าย, MQTT, magic packet, ping สถานะ
        ├── devices.example.h ตัวอย่างรายการเครื่อง → คัดลอกเป็น devices.h
        └── secrets.example.h ตัวอย่างรหัส Wi-Fi/MQTT → คัดลอกเป็น secrets.h
```

`devices.h` และ `secrets.h` มี MAC, IP และรหัสผ่านจริง จึงอยู่ใน `.gitignore` ไม่ขึ้น GitHub

## MQTT topics

| Topic | ทิศทาง | ข้อมูล | retained |
|---|---|---|---|
| `pcwol/<id>/cmd` | แอป → ESP32 | `wake` | ไม่ |
| `pcwol/<id>/state` | ESP32 → แอป | `on` / `off` | ใช่ |
| `pcwol/<id>/log` | ESP32 → แอป | `magic packet sent` หรือข้อความ error | ไม่ |
| `pcwol/devices` | ESP32 → แอป | `[{"id":"pc1","name":"PC ที่บ้าน"}]` | ใช่ |
| `pcwol/esp32/status` | ESP32 → แอป | `online` / `offline` (Last Will) | ใช่ |

- `<id>` คือ id ของเครื่องใน `devices.h` เช่น `pc1`
- สถานะ `on` เมื่อ ping ตอบ และ `off` เมื่อไม่ตอบ 2 รอบติดกัน (กันสถานะกระพริบ)
- ถ้า ESP32 หลุด broker จะประกาศ `offline` แทนให้ แอปจะแสดง "บอร์ดออฟไลน์"
- `cmd` ห้ามส่งแบบ retained ไม่อย่างนั้น PC จะถูกเปิดเองทุกครั้งที่ ESP32 ต่อใหม่

## วิธีติดตั้ง

### 1. MQTT broker (EMQX Serverless)
1. สมัครที่ emqx.com แล้วสร้าง deployment แบบ **Serverless** (spend limit = 0 ไม่เสียเงิน)
2. เมนู Access Control → Authentication สร้างผู้ใช้ 2 คน คนหนึ่งสำหรับบอร์ด อีกคนสำหรับแอป ตั้งชื่อที่เดายากและใช้รหัสผ่านสุ่ม เช่นจาก `openssl rand -base64 18`
3. ดาวน์โหลดใบรับรอง CA จากหน้า Overview (DigiCert Global Root G2)

### 2. ตั้งค่า PC เป้าหมาย (Windows)
1. ต่อ PC กับเราเตอร์ด้วย**สาย LAN** (Wi-Fi ใช้ปลุกเครื่องไม่ได้)
2. BIOS: เปิด Wake-on-LAN (บางยี่ห้อใช้ชื่อ Power On by PCI-E / Resume by LAN) และปิด ErP
3. Device Manager → การ์ดแลน → Power Management: ติ๊ก *Allow this device to wake the computer* และ *Only allow a magic packet to wake the computer*
4. ปิด Fast Startup (Control Panel → Power Options → Choose what the power buttons do)
5. เปิดกฎ firewall *File and Printer Sharing (Echo Request – ICMPv4-In)* ให้ตอบ ping เพื่อให้แอปเห็นสถานะ
6. ตั้ง IP ของ PC ให้คงที่ด้วย DHCP Reservation ในเราเตอร์ แล้วจด MAC กับ IP จาก `ipconfig /all`

### 3. Firmware ESP32-S3
1. ติดตั้ง VS Code + ส่วนเสริม PlatformIO แล้วเปิดโฟลเดอร์ `firmware/`
2. คัดลอก `secrets.example.h` เป็น `secrets.h` ใส่รายการ Wi-Fi (**ต้องเป็น 2.4 GHz** ใส่ได้หลายเครือข่าย บอร์ดจะต่อตัวที่เจอและสัญญาณแรงที่สุดเอง) และรหัส MQTT
3. คัดลอก `devices.example.h` เป็น `devices.h` ใส่ MAC และ IP ของ PC
4. เสียบบอร์ดที่พอร์ต UART แล้วกด Upload (บน Linux ต้องเพิ่มผู้ใช้เข้ากลุ่ม `dialout` ก่อน)
5. Serial Monitor ต้องขึ้น `ต่อแล้ว IP = ...` และ `กำลังต่อ MQTT: ... สำเร็จ`
6. ใช้งานจริง: เสียบบอร์ดกับที่ชาร์จ USB 5V (ไม่ควรเสียบกับ USB ของ PC เพราะไฟจะดับตอนปิดเครื่อง)

### 4. แอปบน iPhone
1. เปิดลิงก์แอปด้วย **Safari**
2. กด **ตั้งค่า** → ใส่ที่อยู่ broker (`wss://...:8084/mqtt`) ชื่อผู้ใช้และรหัสผ่านของแอป → ติ๊ก *จำรหัสผ่านไว้ในเครื่องนี้* → **เชื่อมต่อ**
3. กด **Share** → **Add to Home Screen**

รหัสผ่านไม่ได้อยู่ในโค้ดแอป ผู้ใช้กรอกเองและเก็บไว้ในเครื่องของตัวเองเท่านั้น

## ผลการทดสอบ

| การทดสอบ | วิธี | ผล |
|---|---|---|
| ESP32 ส่ง magic packet ถูกต้อง | ดักด้วย `tcpdump -X 'udp port 9'` เห็น `FF×6` + MAC×16 รวม 102 ไบต์ | ✅ ผ่าน |
| ESP32 เลือกต่อ Wi-Fi จากรายการหลายเครือข่าย | เปิดไว้ 2 เครือข่าย บอร์ดต่อตัวที่สัญญาณแรงกว่าเอง | ✅ ผ่าน |
| ESP32 ต่อ broker ผ่าน TLS | Serial Monitor และ `pcwol/esp32/status` = `online` | ✅ ผ่าน |
| สั่งผ่าน broker แล้ว ESP32 ทำงาน | `mosquitto_pub` ส่ง `wake` → ได้ `magic packet sent` | ✅ ผ่าน |
| ping สถานะ | เครื่องเปิดได้ `on`, IP ที่ไม่มีเครื่องได้ `off` | ✅ ผ่าน |
| คำสั่งผิดหรือ id ที่ไม่มีในระบบ | ส่ง `reboot` ได้ `unknown command`, ส่งไป id ที่ไม่มี ESP32 ไม่ทำอะไร | ✅ ผ่าน |
| เปิด PC จริงจากแอปบน iPhone | PC ปิดอยู่ → กดเปิดคอมในแอป → PC บูต สถานะเปลี่ยนเป็นเปิดอยู่ | ✅ ผ่าน |

## ข้อจำกัด

- ESP32-S3 ต่อได้เฉพาะ Wi-Fi **2.4 GHz** และต้องอยู่วงแลนเดียวกับ PC (ห้ามใช้ Wi-Fi แบบ Guest)
- Wi-Fi ที่มี client isolation หรือต้อง login ผ่านหน้าเว็บ (เช่น Wi-Fi มหาวิทยาลัย) ใช้กับระบบนี้ไม่ได้
- PC ต้องต่อสาย LAN และเสียบปลั๊กไว้ตลอด
- เปิดเครื่องได้อย่างเดียว ปิดเครื่องหรือแก้เครื่องค้างจากแอปไม่ได้
- รายการเครื่องและรายการ Wi-Fi ฝังอยู่ใน firmware ถ้าเพิ่มเครื่องหรือ Wi-Fi ใหม่ต้องอัปโหลดใหม่ (ย้ายไปมาระหว่าง Wi-Fi ที่อยู่ในรายการแล้วไม่ต้อง)
- สถานะมาจาก ping จึงขึ้น "เปิดอยู่" ตั้งแต่ Windows ต่อเน็ตได้ ไม่ใช่ตอนที่พร้อมใช้งานเต็มที่

## ความปลอดภัย

- เชื่อมต่อ broker ด้วย TLS ทั้งฝั่ง ESP32 (ตรวจใบรับรอง CA) และแอป (wss)
- แยกบัญชี MQTT ระหว่างบอร์ดกับแอป และควรใช้รหัสสุ่มที่ยาว เพราะ broker เปิดสู่อินเทอร์เน็ต
- ไฟล์ที่มีรหัสผ่านและข้อมูลเครื่องจริงไม่ขึ้น GitHub
- ESP32 ทำแค่ส่ง magic packet และ ping ไม่มีสิทธิ์เข้าถึงข้อมูลใน PC
