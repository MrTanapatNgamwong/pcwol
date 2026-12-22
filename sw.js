// เก็บไฟล์ของแอปไว้ในเครื่อง ให้เปิดแอปได้เร็วแม้เน็ตช้า
// แก้ไฟล์แอปแล้วให้เปลี่ยนเลขเวอร์ชันนี้ มือถือจะโหลดของใหม่
const CACHE = 'pcwol-v4';
const FILES = ['./', 'index.html', 'manifest.webmanifest', 'icon-180.png', 'icon-192.png', 'icon-512.png'];

self.addEventListener('install', e => {
  e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting()));
});

self.addEventListener('activate', e => {
  e.waitUntil(caches.keys()
    .then(keys => Promise.all(keys.filter(k => k !== CACHE).map(k => caches.delete(k))))
    .then(() => self.clients.claim()));
});

// ไฟล์ของแอป: ลองโหลดใหม่จากเน็ตก่อน ถ้าไม่ได้ค่อยใช้ของที่เก็บไว้
self.addEventListener('fetch', e => {
  const url = new URL(e.request.url);
  if (e.request.method !== 'GET' || url.origin !== location.origin) return;
  e.respondWith(
    fetch(e.request)
      .then(res => { const copy = res.clone(); caches.open(CACHE).then(c => c.put(e.request, copy)); return res; })
      .catch(() => caches.match(e.request))
  );
});
