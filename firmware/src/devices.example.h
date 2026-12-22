// รายการ PC ที่ระบบนี้ควบคุม (เปิดเครื่องด้วย Wake-on-LAN อย่างเดียว)
// เพิ่มเครื่องใหม่ = เพิ่มอีก 1 บรรทัดใน DEVICES แล้วอัปโหลดใหม่
//
//   id    ใช้ใน topic ห้ามซ้ำ ใช้ a-z 0-9 และ - เท่านั้น
//   name  ชื่อที่แสดงในแอป
//   mac   MAC ของการ์ดแลนแบบมีสาย (ใช้ส่ง magic packet)
//   ip    IP ของเครื่อง (ใช้ ping เช็กสถานะ) ควรตั้งให้คงที่ใน DHCP reservation ของเราเตอร์
//
// ไฟล์ devices.h มีข้อมูลเครื่องจริง จึงไม่ขึ้น GitHub
// เริ่มใช้ครั้งแรก: คัดลอก devices.example.h เป็น devices.h แล้วแก้ค่า
#pragma once
#include <Arduino.h>

struct Device {
  const char* id;
  const char* name;
  uint8_t mac[6];
  const char* ip;
};

static const Device DEVICES[] = {
  {"pc1", "PC ที่บ้าน", {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF}, "192.168.1.50"},
  // {"pc2", "PC ห้องแล็บ", {0x11, 0x22, 0x33, 0x44, 0x55, 0x66}, "192.168.1.51"},
};

static const int DEVICE_COUNT = sizeof(DEVICES) / sizeof(DEVICES[0]);
