# ต้นฉบับคู่มือผู้ใช้ (PDF)

ไฟล์ PDF ที่ได้อยู่ที่ `docs/Carewalk-คู่มือการใช้งาน.pdf`

สร้างใหม่หลังแก้ `manual.html`:

1. ดาวน์โหลดฟอนต์ Sarabun และ Noto Sans Thai (Google Fonts, สัญญาอนุญาต OFL) ไว้ใน `manual/fonts/` พร้อมไฟล์ `local.css` ที่ประกาศ `@font-face` ชี้ไปยังไฟล์ฟอนต์
2. รัน `node manual/render.cjs "$PWD/docs/Carewalk-คู่มือการใช้งาน.pdf"` (ต้องมี Playwright และ Chromium)

ภาพใน `img/` ถ่ายจากหน้าเครื่องและเว็บดูประวัติด้วยข้อมูลสมมติ
