# สรุปคำสั่ง mosquitto สำหรับทดสอบ pcwol

ใช้ `mosquitto_sub` ดูข้อความ และ `mosquitto_pub` ส่งข้อความ ผ่าน MQTT broker ของโปรเจค
ใช้ทดสอบระบบได้โดยไม่ต้องเปิดแอป และใช้ดูว่าบอร์ดกับแอปส่งอะไรหากัน

ติดตั้งบน Ubuntu:

```bash
sudo apt install mosquitto-clients
```

## ส่วนที่ทุกคำสั่งต้องใส่

| ตัวเลือก | ค่า | ความหมาย |
|---|---|---|
| `-h` | `ที่อยู่broker` | ที่อยู่ broker ของคุณ ดูได้ที่หน้า Overview ของ EMQX Serverless |
| `-p` | `8883` | พอร์ต MQTT แบบ TLS |
| `--cafile` | `~/Downloads/emqxsl-ca.crt` | ใบรับรอง CA ของ EMQX (DigiCert Global Root G2) |
| `-u` | `'ชื่อผู้ใช้'` | ชื่อผู้ใช้ที่สร้างไว้ใน EMQX |
| `-P` | `'รหัสผ่าน'` | รหัสผ่านของผู้ใช้นั้น |

ทุกคำในตัวอย่างที่เป็นภาษาไทย (ที่อยู่broker, ชื่อผู้ใช้, รหัสผ่าน) ให้ลบออกทั้งคำแล้วใส่ค่าจริงแทน

> อย่าบันทึกรหัสผ่านจริงลงในไฟล์นี้

## Topic ของโปรเจค

| Topic | ใครส่ง | ข้อมูล | เก็บค้าง (retained) |
|---|---|---|---|
| `pcwol/<id>/cmd` | แอป | `wake` | ไม่ |
| `pcwol/<id>/state` | ESP32 | `on` / `off` | ใช่ |
| `pcwol/<id>/log` | ESP32 | ผลการสั่งงาน เช่น `magic packet sent` | ไม่ |
| `pcwol/devices` | ESP32 | รายชื่อเครื่อง JSON เช่น `[{"id":"pc1","name":"PC ที่บ้าน"}]` | ใช่ |
| `pcwol/esp32/status` | ESP32 | `online` / `offline` (offline ส่งโดย broker ผ่าน Last Will) | ใช่ |

`<id>` คือรหัสเครื่องใน `devices.h` เช่น `pc1`

## ดูข้อมูล (subscribe)

ดูทุกอย่างในโปรเจค:

```bash
mosquitto_sub -h ที่อยู่broker -p 8883 --cafile ~/Downloads/emqxsl-ca.crt -u 'ชื่อผู้ใช้' -P 'รหัสผ่าน' -t 'pcwol/#' -v
```

ผลที่ได้ประมาณนี้ (ข้อความแบบ retained ขึ้นทันทีที่ต่อได้):

```
pcwol/esp32/status online
pcwol/devices [{"id":"pc1","name":"PC ที่บ้าน"}]
pcwol/pc1/state off
```

กด `Ctrl+C` เพื่อหยุด

ดูเฉพาะเรื่อง เปลี่ยนค่าหลัง `-t`:

| `-t` | ดูอะไร |
|---|---|
| `'pcwol/#'` | ทุกอย่าง (`#` = ทุกระดับที่อยู่ข้างใต้) |
| `'pcwol/+/state'` | สถานะเปิด/ปิดของทุกเครื่อง (`+` = แทนได้ 1 ระดับ) |
| `'pcwol/pc1/log'` | ผลการสั่งงานของ pc1 |
| `'pcwol/esp32/status'` | บอร์ดออนไลน์อยู่ไหม |
| `'pcwol/+/cmd'` | คำสั่งที่แอปส่งมา |

ใส่ `-t` หลายครั้งในคำสั่งเดียวได้ เช่น `-t 'pcwol/+/state' -t 'pcwol/+/log'`

### ตัวเลือกเสริมของ mosquitto_sub

| ตัวเลือก | ความหมาย |
|---|---|
| `-v` | แสดงชื่อ topic หน้าข้อความ |
| `-F '%I %t %p'` | แสดงเวลา, topic และข้อความ (ใช้แทน `-v`) |
| `-C 1` | รับครบ 1 ข้อความแล้วหยุดเอง |
| `-W 5` | ไม่มีข้อความภายใน 5 วินาทีให้หยุด |
| `-R` | ไม่แสดงข้อความเก่าที่ retained ไว้ ดูเฉพาะของใหม่ |
| `-d` | แสดงรายละเอียดการเชื่อมต่อ ใช้หาสาเหตุตอนต่อไม่ได้ |

ตัวอย่าง เช็คเร็วๆ ว่าบอร์ดออนไลน์ไหม:

```bash
mosquitto_sub -h ที่อยู่broker -p 8883 --cafile ~/Downloads/emqxsl-ca.crt -u 'ชื่อผู้ใช้' -P 'รหัสผ่าน' -t 'pcwol/esp32/status' -C 1 -W 5
```

## ส่งข้อความ (publish)

สั่งเปิด pc1 (เหมือนกดปุ่มในแอป):

```bash
mosquitto_pub -h ที่อยู่broker -p 8883 --cafile ~/Downloads/emqxsl-ca.crt -u 'ชื่อผู้ใช้' -P 'รหัสผ่าน' -t 'pcwol/pc1/cmd' -m 'wake' -q 1
```

> ห้ามใส่ `-r` ตอนส่ง `wake` ไม่อย่างนั้น broker จะเก็บคำสั่งไว้ แล้วบอร์ดสั่งเปิดคอมซ้ำทุกครั้งที่รีสตาร์ท

ลบข้อความ retained ที่ค้างอยู่ (เช่น ของเครื่องที่เลิกใช้แล้ว):

```bash
mosquitto_pub -h ที่อยู่broker -p 8883 --cafile ~/Downloads/emqxsl-ca.crt -u 'ชื่อผู้ใช้' -P 'รหัสผ่าน' -t 'pcwol/ชื่อเครื่อง/state' -r -n
```

### ตัวเลือกของ mosquitto_pub

| ตัวเลือก | ความหมาย |
|---|---|
| `-t` | topic ที่จะส่ง |
| `-m` | ข้อความ |
| `-q 1` | ให้ broker ยืนยันว่าได้รับ (QoS 1) |
| `-r` | ให้ broker เก็บข้อความนี้ไว้ (retained) |
| `-n` | ส่งข้อความว่าง ใช้คู่กับ `-r` เพื่อลบ retained |

## ขั้นตอนทดสอบทั้งระบบ

1. เปิดเทอร์มินัล 2 หน้าต่าง
2. หน้าต่างแรก รันคำสั่ง subscribe `'pcwol/#'` ทิ้งไว้
3. หน้าต่างที่สอง รันคำสั่ง publish `wake` (หรือกดปุ่มในแอป)
4. หน้าต่างแรกจะเห็นตามลำดับ:

```
pcwol/pc1/cmd wake
pcwol/pc1/log magic packet sent
pcwol/pc1/state on        ← ขึ้นหลังเครื่องบูตเสร็จ ราว 30–60 วินาที
```

ส่งคำสั่งที่บอร์ดไม่รู้จัก เช่น `-m 'test'` จะได้ `pcwol/pc1/log unknown command: test`

## ข้อความผิดพลาดที่เจอบ่อย

| ข้อความ | สาเหตุ / วิธีแก้ |
|---|---|
| `Connection error: Connection Refused: bad user name or password.` | ชื่อผู้ใช้หรือรหัสผ่านผิด เช็คว่าไม่ได้พิมพ์คำว่า รหัสผ่าน ลงไปตรงๆ |
| `Error: Unable to load CA certificates` / `certificate verify failed` | หาไฟล์ `emqxsl-ca.crt` ไม่เจอ หรือใส่ path ผิด |
| `Error: Connection refused` / ค้างนาน | พอร์ตหรือที่อยู่ broker ผิด หรือเน็ตบล็อกพอร์ต 8883 |
| subscribe ได้แต่ไม่มีอะไรขึ้นเลย | บอร์ดยังไม่เคยต่อ broker (ไม่มีข้อความ retained) ลองดู Serial ของบอร์ด |
| `pcwol/esp32/status offline` | บอร์ดหลุดจาก broker (broker แจ้งหลังเงียบไปราว 90 วินาที) เช็คไฟเลี้ยงและ Wi-Fi ของบอร์ด |

## ใช้บน Windows (cmd)

1. ติดตั้ง mosquitto จาก https://mosquitto.org/download/
2. เข้าโฟลเดอร์ก่อนรันคำสั่ง: `cd "C:\Program Files\mosquitto"`
3. ใช้เครื่องหมาย `"` แทน `'` ทุกที่
4. เปลี่ยน path ของไฟล์ CA เช่น `--cafile "C:\Users\ชื่อผู้ใช้\Downloads\emqxsl-ca.crt"`

```bat
mosquitto_sub -h ที่อยู่broker -p 8883 --cafile "C:\Users\ชื่อผู้ใช้\Downloads\emqxsl-ca.crt" -u "ชื่อผู้ใช้" -P "รหัสผ่าน" -t "pcwol/#" -v
```
