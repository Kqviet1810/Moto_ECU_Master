# 03 – Phân tích bảo vệ mạch Rev 12/12/2026 (nguồn 12 V xe, jack J1, K-line, CAN, USB)

Nguồn sơ đồ: `SCH_Moto_ECU_Master_2026-12-12.pdf` (1 trang, EasyEDA, 2318×914 pt).
BOM tham chiếu: bản 30/11 (chưa có BOM mới hơn sơ đồ 12/12 → **mọi chỗ "theo BOM" cần đối chiếu lại**).
Ngày phân tích: 14/12/2026. Người dùng: KQV. Ngôn ngữ: tiếng Việt.

> **Phạm vi & nguyên tắc.** Tài liệu này chỉ *đọc sơ đồ + đối chiếu datasheet*. Không có đo đạc thực tế trên board, không có kiểm thử ISO/EMC. Mọi con số đều ghi nguồn; chỗ nào **chưa tra được** thì đánh dấu `❓ chưa xác minh`. Không có mục nào trong tài liệu này được hiểu là "đã chứng nhận an toàn".
> Phù hợp ràng buộc dự án: chỉ đọc/chẩn đoán không xâm lấn, không ghi ECU, không áp dụng mặc định OBD-II ô tô cho xe máy, không khẳng định xe hỗ trợ khi chưa có bằng chứng (Vision: giao thức **chưa xác minh**).

---

## 0. Tóm tắt kết luận (đọc phần này nếu bạn bận)

| # | Kết luận | Mức |
|---|---|---|
| 1 | **Cắm sai cực 12 V**: các mạch *sau* D1 (XL1509, L9637D, Q8…) được D1 SS34 chặn. Nhưng **C1 220 µF (điện phân) và D2 nằm trước D1** → khi đấu ngược, C1 chịu ngược áp ~12 V và dòng ngược chỉ bị cầu chì giới hạn (không phải D1). Bảo vệ thực tế = cầu chì ngắt, C1 có thể hỏng/phồng. (D2 là TVS hai chiều: ở −14 V chưa dẫn, ở ≤ −20 V mới dẫn.) | ⚠️ Chặn được phần sau D1, **C1 không được bảo vệ** |
| 2 | **Chạm/chập K-line**: L9637D giới hạn dòng K ≈ 60 mA (30–100 mA), R34 510 Ω/R2512 + D9 SMF24CA. Chạm GND hoặc +12 V đều chịu được. | ✅ OK |
| 3 | **CAN**: `R33 120 Ω` nối cứng CANH–CANL ⇒ khi cắm vào CAN bus xe máy đã có 2 điện trở đầu cuối sẵn, thêm 1 cái thứ 3 → tải ≈ 40 Ω, có thể làm lỗi bus. TVS D7/D8 SMF24CA **không bảo vệ được SN65HVD230** (bus abs max −4…16 V, TVS chỉ bắt đầu dẫn ≥ 26,7 V). | ❌ Phải sửa trước khi nối CAN vào xe |
| 4 | **Cầu chì**: sơ đồ ghi `2.5A/32V` nhưng BOM ghi footprint `FUSE 0451002`. Theo Littelfuse, **0451002 = 2,0 A**, 2,5 A là `045102.5`. Không khớp. | ⚠️ Sửa nhãn hoặc BOM |
| 5 | **Cầu chì chỉ nằm trên board** – đoạn dây từ xe tới jack **không được bảo vệ**. Cần cầu chì inline (1–2 A) ngay tại điểm lấy điện. | ⚠️ Nên thêm |
| 6 | **12V_ECU (J1.5)**: mặc định OFF (R44 100 k kéo cổng Q8 lên). Nhưng nếu nối chân này vào +12 V xe, dòng chạy ngược qua diode thân Q8 vào 12V-D, **vòng qua cầu chì + TVS**. Không nối J1.5 vào xe khi chưa cần cấp nguồn ngược. | ⚠️ |
| 7 | **ECU_RST / ECU_BOOT / ECU_RX / ECU_TX / VREF**: không có TVS, có điện trở kéo lên 3,3 V / VREF. VREF ≈ 3,0 V *kể cả khi MT3608 tắt* (đường diode–cuộn cảm). Có thể cấp ngược/ghì reset ECU xe. **Khi test K-line chỉ nối K + GND + 12 V, để hở J1.5, 6, 8, 9, 10, 11, 12.** | ⚠️ Rủi ro vận hành |
| 8 | **Hao ắc quy xe khi cắm thường trực**: XL1509 luôn bật (EN nối GND), Iq 2–10 mA; nút SW1 chỉ cắt buck 3,3 V. **Rút jack khi không dùng.** | ⚠️ |
| 9 | **Chuẩn**: ISO 16750-2 / ISO 7637-2 **không áp dụng cho xe máy** (phạm vi ghi rõ loại trừ mô tô/xe máy trong ISO 16750-2:2023). Chỉ dùng làm tham chiếu "mức khắt khe tương đối". Mạch **không** chịu được load dump không triệt tiêu (79–101 V). | ℹ️ |
| 10 | **Còn chưa xác minh** (xem mục 9): điện áp thực tế điểm lấy nguồn trên Vision, dung lượng ắc quy, giao thức ECU Vision, linh kiện thực tế lắp (hãng chip HVD230, F1 0805). | ❓ |

---

## 1. Đọc sơ đồ – các khối liên quan bảo vệ

### 1.1 J1 (HDR-TH-2.0-2X6P) – 12 chân

| Chân | Net | Ghi chú |
|---|---|---|
| 1, 2 | 12V | Cấp từ xe vào |
| 3, 4 | GND | |
| 5 | 12V_ECU | Ngõ ra có công tắc (Q8) – **mặc định OFF** |
| 6 | ECU_RX | Qua Q13 BSS138 (dịch mức) |
| 7 | **K_LINE** | Qua L9637D |
| 8 | ECU_TX | Qua Q11 BSS138 |
| 9 | CANH | |
| 10 | ECU_RST | Q12 open-drain |
| 11 | CANL | |
| 12 | ECU_BOOT | Q10 open-drain |

CN1 (WF-ZH1.5-4P): 3,3 V / RX / TX / GND (UART debug).

### 1.2 Đường nguồn 12 V (đọc từ sơ đồ)

```
12V (J1.1,2) ─ U17 cầu chì ─ nút ─ D2 SMBJ18CA → GND
                              ├─ R2 91k / R1 10k → G2 (đo 12 V)
                              ├─ C1 220µF/35V
                              └─ D1 SS34 → "12V-D"
12V-D ─┬─ XL1509-5.0 (L1 68µH, D3, C2 470µF/16V) → 5V-R
       ├─ R34 510Ω (R2512) → K_LINE (L9637D VS)
       └─ Q8 AO4407A (P-MOS) → U20 0,05Ω → F2 PTC → 12V_ECU
5V-R ─ OVP (R4 27k/R6 22,1k, TL431, Q2 MMBT3906K, Q1 AO3407A, zener 9,1V) → 5V-S
5V-S ─ D4 SS34 → VSYS (cũng là chân VCC của TP4056A), U6 BAT54C → G-P
VBUS_F (USB-C, F1 PTC, D5 USBLC6-2SC6) ─ D6 SS34 → VSYS
BAT ─ Q5 AO3407A ─ VSYS ─ SY8089 (3,3 V buck, EN_BUCK qua Q4 + SW1/U7)
```

---

## 2. Datasheet đã tra (có nguồn)

| Linh kiện | Thông số quan trọng | Nguồn |
|---|---|---|
| **L9637D** (ST) | VS 4,5–36 V (xung 40 V); pin K: −24 V…VS; K bảo vệ ngắn mạch GND/VS, **I_K ngắn mạch ≈ 60 mA (30–100)**; R_K(on) 10–30 Ω; mọi chân Hi-Z khi mất VS/GND; K tắt nếu TX hở; TX pull-up trong 10–40 kΩ; khuyến cáo pull-up ngoài K→VS ≤ 5 kΩ; ESD ±2 kV HBM | ST L9637D, Doc ID 1765 Rev 8 |
| **SN65HVD230** (TI Rev O) | Chân bus abs max **−4…16 V**, xung ±25 V qua 100 Ω, HBM ±16 kV; VCC abs max 6 V; **RS cao (>0,75 VCC) = standby/listen-only** (driver tắt, receiver chạy); RS = GND = high speed; D hở ⇒ recessive; chân bus Hi-Z khi mất nguồn; khuyên pull-up ngoài 1–10 kΩ trên D | TI SN65HVD230 datasheet Rev O |
| ⚠️ HVD230 mâu thuẫn nguồn | Một app brief TI ghi "±36 V" cho HVD23x, bản clone Huaguan ghi ±40 V → **chip thực tế lắp trên board quyết định**. Dùng số TI Rev O (−4…16 V) cho thiết kế an toàn | TI app brief; Huaguan DS |
| **SMF24CA** (D7, D8, D9) | VR 24 V, VBR 26,7–29,5 V, **Vc 38,9 V @ 5,1 A**, 200 W | datasheet SMF24CA |
| **SMBJ18CA** (D2) | VR 18 V, VBR 20–22,1 V, **Vc 29,2 V @ ~20,5 A**, 600 W (10/1000 µs) | datasheet SMBJ18CA |
| **XL1509-5.0** | Vin vận hành 4,5–40 V, abs max 45 V (một bản ghi 40 V); **Iq (EN=0) 2–10 mA**, dòng shutdown (EN=5 V) 80–200 µA; limit dòng ~4 A; ngưỡng EN: bật <0,8 V, tắt >1,4 V | XLSEMI XL1509 Rev 2.6/2.0; Guorui bản A1.0 (Iq 5–10 mA) |
| **INA219** | IN+/IN− common-mode −0,3…26 V, vi sai ±26 V (abs max) | TI INA219 |
| **MT3608** | IN/EN abs max 26 V, SW 30 V, FB 0,6 V; **khi EN thấp mạch boost *không* ngắt tải**: VOUT ≈ VIN − V_diode qua cuộn cảm + diode | Aerosemi MT3608 |
| **TP4056** | TEMP nối GND ⇒ tắt NTC; I_BAT = 1100/R_PROG(kΩ) (bản mới) hoặc 1200/R (bản cũ) ⇒ R13 2,7 kΩ ≈ 407–444 mA; VCC abs max 8 V (một số bản 7 V) | NanJing Top Power TP4056 |
| **Cầu chì 0451002** | **Littelfuse Nano2 0451 series, 2,0 A**, very-fast-acting, 125 V; mở ≤ 5 s tại 200 %, chịu 100 % tối thiểu 4 h. (2,5 A là mã `045102.5`) | Littelfuse 0451 datasheet |
| **AO4407A** (Q8) | V_DS −30 V, **V_GS ±25 V (AOS gốc)**, I_D −12 A, R_DS(on) ≤ 13 mΩ @−10 V, diode thân V_SD −1 V; *clone (MSK, ElecSuper) ghi V_GS ±20 V* | AOS Rev 11.1 (03/2024) |
| **AO3407A** (Q1,Q4,Q5) | V_DS −30 V, V_GS ±20 V, I_D −4,3 A | AOS Rev 5.1 |
| **BSS138K** (Q9–Q13) | V_DSS 50 V, V_GS ±20 V, I_D 0,31 A, gate có bảo vệ ESD | Diodes DS39383 Rev 5-2 |
| **SY8089 / SY8089A** | **V_IN 2,7–5,5 V, abs max 6,0 V**; EN/FB ≤ VIN+0,6; ordering `SY8089AAC` (SY8089) & `SY8089AAAC` (SY8089A) cùng SOT23-5 → **BOM `SY8089AAAC` là mã hợp lệ** (bản A: hiccup khi ngắn mạch, không latch OVP) | Silergy SY8089 Rev 1.0B |
| **PTC 1812L150/24** (F2) | I_hold 1,5 A, **I_trip 3,0 A**, **V_max 24 V**, I_max 20 A, thời gian trip tối đa 1,5 s @ 8 A, R 0,04–0,12 Ω | Littelfuse 1812L Series (06/2024) |
| PTC `SMD0805-110-24V` (F1 USB) | ❓ chưa tra đúng datasheet của hãng bán – giả định I_hold 1,1 A / V_max 24 V | — |
| **ESP32-S3 reset state** | GPIO39 (MTCK), 40 (MTDO), 41 (MTDI), 42 (MTMS): sau reset **chỉ IE=1, không pull** (MTCK có WPU nếu eFuse JTAG chưa tắt); GPIO45, GPIO46: **WPD (pull-down)**; GPIO0: WPU; GPIO3: **floating** (strapping) | Espressif TRM v1.8, Hardware Design Guidelines |
| **ISO 16750-2:2023** | Phạm vi: *"not intended to apply to … motorcycles and mopeds"*; reverse −14 V/60 s; jump start 26 V/60 s; quá áp dài hạn 18 V/60 min; transient 18 V/400 ms; load dump A 79–101 V (Ri 0,5–4 Ω, 40–400 ms), load dump B (có triệt) 27–35 V | ISO 16750-2:2023; Intepro; Microchip DS00006186 |
| **ISO 7637-2:2011** | Xung dẫn dọc dây nguồn cho xe du lịch/thương mại (12/24 V); pulse 1 (âm, cắt tải cảm), 2a (+50 V/50 µs), 3a/3b (±200 V/150 ns), 5a/5b (load dump) | ISO 7637-2 |

---

## 3. Phân tích từng khối

### 3.1 Cực tính ngược & quá áp 12 V

**Đường bảo vệ:** U17 (cầu chì) → D2 TVS 2 chiều → D1 SS34.

| Trường hợp | Diễn biến theo sơ đồ + datasheet | Kết quả |
|---|---|---|
| Ngược cực −12…−14 V | D1 (SS34) khóa phần sau; D2 (hai chiều) ở −14 V < VBR (−20 V) không dẫn. Nhưng C1 220 µF/35 V (điện phân, phân cực) và cầu phân áp R2/R1 nằm *trước* D1 ⇒ **C1 bị ngược áp ~12 V**; điện phân thường chỉ chịu ngược ≈ 1 V ⇒ dòng ngược lớn, C1 nóng/phồng, cầu chì có thể ngắt | ⚠️ Phần sau D1 an toàn; **C1 bị hại**. Đề xuất: đặt D1 trước C1 (hoặc thêm P-MOS ngược cực), hoặc dùng C1 không phân cực/gốm 35 V |
| Ngược cực −14 V (ISO 16750-2 reverse, 60 s) | Như trên | Phần sau D1 an toàn; C1 như trên |
| Sạc sai (máy phát hỏng) 18 V/60 phút | D2 VR = 18 V (rò ≤ 1 µA typ.), VBR min 20 V → không dẫn đáng kể; XL1509 (40 V) OK; TVS không chạy | ✅ |
| Jump-start 24 V / 60 s | 24 V > VBR max 22,1 V ⇒ **D2 dẫn**, clamp ~24–26 V, dòng giới hạn bởi nguồn → cầu chì ngắt (≤ 5 s tại 200 % nếu I ≥ 4 A). TVS có thể hỏng ngắn mạch, cầu chì ngắt → board thường **được cứu** nhưng cầu chì/TVS phải thay | ⚠️ Chấp nhận được, mất cầu chì |
| Xung cắt tải cảm 7637-2 pulse 1 (âm vài chục–150 V), 2a (+50 V) | TVS 600 W: Vc 29,2 V @ 20 A. Phần sau D1 có thể thấy ≈ 28,7 V đỉnh (Vc − Vf SS34) | ⚠️ xem 3.1.1 |
| Load dump không triệt tiêu 79–101 V, Ri 0,5–4 Ω, 40–400 ms | Năng lượng ≫ giới hạn TVS 600 W/1 ms (10/1000 µs) ⇒ TVS hỏng ngắn mạch/cháy, cầu chì ngắt | ❌ Không chịu được; chấp nhận cho thiết bị cắm tạm, **không rút/cắm dây nguồn khi máy đang nổ** |

> ISO 16750-2 / 7637-2 **không dành cho xe máy**. Dùng như thước đo tham chiếu; không phải yêu cầu pháp lý hay chứng nhận cho dự án này. Chuẩn riêng cho xe máy: ❓ chưa tra.

#### 3.1.1 Đỉnh áp sau TVS so với giới hạn linh kiện

| Linh kiện | Giới hạn | Đỉnh dự kiến (Vc D2 29,2 V − Vf D1 ≈ 0,5 V ≈ 28,7 V) | Nhận xét |
|---|---|---|---|
| XL1509 (VIN) | 40–45 V | 28,7 V | ✅ |
| AO4407A (V_DS) | −30 V | 28,7 V | ✅ biên mỏng 1,3 V |
| INA219 (IN±) | 26 V | **28,7 V** | ❌ vượt abs max trong xung ngắn |
| L9637D (VS) | 36 V (xung 40 V) | 28,7 V | ✅ |
| C2 (470 µF/16 V) trên 5V-R | 16 V | 5 V (chỉ lên khi XL1509 hỏng thông S–D) | ⚠️ nếu XL1509 hỏng ngắn, 5V-R có thể lên ~28 V → OVP Q1 cắt 5V-S nhưng C2 16 V có thể nổ |
| MT3608 (IN) | 26 V | ≤ 5,5 V (lấy từ 3,3 V) | ✅ |
| TP4056 (VCC) | 7–8 V | ≤ 5,55 V (sau OVP) − Vf D4 | ✅ |
| SY8089 (VIN) | 6,0 V | ≤ ~5,3 V | ✅ |

⇒ Điểm yếu nhất về điện áp: **INA219 (26 V)** và **C2 16 V**; đều chỉ bộc lộ khi xung > 26 V hoặc XL1509 lỗi, nên mức rủi ro thấp–trung bình.

### 3.2 K-line (J1.7)

**Cấu hình:** L9637D VS = 12V-D; VCC = 3,3 V; R34 510 Ω (R2512) kéo K→VS; D9 SMF24CA K→GND.

| Sự cố | Diễn biến | Kết quả |
|---|---|---|
| K chạm GND | L9637D giới hạn ~60 mA (30–100 mA); R34 thêm đường 11,5–14,5 V/510 Ω = 22–28 mA, công suất 0,26–0,41 W → R2512 (0,5–1 W) chịu được | ✅ |
| K chạm +12 V (xe) | Pin K chịu tới VS; kéo lên bằng ~12 V, chiều dòng thông qua R34 gần như 0 | ✅ |
| K chạm +24 V (jump-start nhầm) | D9 chỉ dẫn > 26,7 V nên 24 V không dẫn; pin K chịu tới VS (VS ≤ 36 V); nhưng khi chính nguồn vào là 24 V thì D2 đã dẫn → cầu chì ngắt | ✅ |
| ESD pin K | L9637D ±2 kV HBM + D9 SMF24CA | ✅ ở mức ESD thông thường; chưa test IEC 61000-4-2 |
| Cắm **chỉ K** (không cấp 12 V) | R34 kéo K lên 12V-D (còn điện qua XL1509/C1 chưa phóng) — K bị kéo xuống theo VS → có thể ghì dây K của ECU | ⚠️ Luôn cắm GND và 12 V trước, K sau |
| Điện áp rò khi VS = 0 | I_Koff −5…25 µA | ✅ rất nhỏ |

Honda Air Blade 2023 (tư liệu tham khảo): K-line yếu, 11,7 V hở mạch, 0,1 V khi tải 1 kΩ → **bắt buộc có pull-up 510 Ω** (R34) – đã có. Không có bằng chứng tương đương cho Vision ⇒ ❓.

### 3.3 CAN (J1.9, J1.11)

| Vấn đề | Chi tiết | Hậu quả | Đề xuất |
|---|---|---|---|
| **R33 120 Ω cố định** | Nối cứng CANH–CANL. Bus xe máy thường đã có 2 điện trở 120 Ω (60 Ω) → thêm 1 cái = 40 Ω | Điện áp dominant giảm, bus có thể lỗi frame, ECU báo lỗi/DTC | Chuyển thành **jumper hàn mặc định hở** (SJ1). Chỉ đóng khi test trên bàn với 1 điện trở |
| **TVS không khớp chip** | SMF24CA bắt đầu dẫn ≥ 26,7 V, Vc 38,9 V; HVD230 chân bus abs max 16 V (TI) | TVS "không bảo vệ" HVD230 ở dải 16–26 V; xung dài hay ngắn mạch lên 12–24 V đều có thể phá chip | Thay chip: **TCAN3414** (±58 V bus fault, ±30 V common-mode, 3,3 V, SOIC-8, đổi chân: chân 8 STB không để hở) hoặc TCAN332 (±14 V, nhẹ hơn); hoặc dùng TVS thấp áp (VR ≈ 12 V) + điện trở nối tiếp |
| **RS nối GND** | High-speed luôn bật; chip thực sự có thể **phát** lên bus | Rủi ro phát nhầm khung lên bus xe | Dùng TWAI **listen-only** trong firmware; cân nhắc kéo RS lên 3,3 V qua jumper (standby/listen-only đúng nghĩa phần cứng) |
| **TX_Can nổi** | Khi ESP32 chưa khởi tạo, D hở ⇒ recessive (OK), nhưng datasheet khuyên pull-up 1–10 kΩ | Thấp | Thêm R 10 kΩ kéo TX_Can lên 3,3 V |
| Không có choke chế độ chung | Bus ô tô dài, nhiễu EMC | Tuỳ | Chưa cần giai đoạn đọc thử |

**Kết luận:** CAN chưa nên nối vào xe cho tới khi sửa R33 và quyết định chip bus. K-line (đường chính của Vision, chưa xác minh) không bị ảnh hưởng.

### 3.4 Chân ECU phụ (RX, TX, RST, BOOT, 12V_ECU, VREF)

| Chân | Mạch | Rủi ro | Ghi chú |
|---|---|---|---|
| ECU_RST (J1.10) | Q12 BSS138 kéo xuống (R 100 Ω nối tiếp; kéo lên 4,7 kΩ lên 3,3 V – R65/R66, chưa đối chiếu lại số hiệu trên sơ đồ ❓) | Có thể reset ECU nếu Q12 bật | Gate có R59 100 k kéo xuống ⇒ **tắt khi reset ESP32 (G42 chỉ IE)** ✅ |
| ECU_BOOT (J1.12) | Q10 tương tự (G41, R57/R58) | Kích hoạt bootloader ECU nếu bật | gate R67 100 k kéo xuống ✅ |
| ECU_TX/RX (J1.8/6) | Q11/Q13 dịch mức, kéo lên VREF qua 10 k | Cấp ngược ECU qua kéo lên; VREF ≈ 3,0 V kể cả khi MT3608 tắt (MT3608 không ngắt đầu ra) | **Để hở khi chỉ test K-line** |
| 12V_ECU (J1.5) | Q8 P-MOS, mặc định OFF; INA219/U20 đo dòng | Cấp ngược từ xe vào J1.5 → qua diode thân Q8 vào 12V-D, bỏ qua cầu chì/TVS (còn PTC F2 1,5 A) | **Không nối J1.5 vào +12 V xe** |
| ECU pins không TVS | — | ESD/xung 12 V lên các chân này → phá BSS138 (50 V) thường chịu, nhưng ESP32 sau lớp dịch mức an toàn hơn; 1 phần chưa bảo vệ | OK cho giai đoạn nghiên cứu |

Gate BSS138 chịu ±20 V; mạch gate: G39–G42 (ESP32-S3) sau reset ở trạng thái **vào, không pull** (TRM) ⇒ gate được các R pulldown 100 k giữ ở mức thấp → Q9/Q10/Q12 tắt khi ESP32 reset ✅. GPIO45 (nối EN MT3608, có R54 100 k xuống GND) và GPIO46 có pull-down nội khi reset ⇒ MT3608 tắt lúc khởi động ✅ (GPIO45 là strapping VDD_SPI; mức 0 = 3,3 V, đúng với module N4R2). GPIO3 (strapping, **floating**) gắn ECU_RX/Q13: cần đảm bảo không kéo cứng ở lúc reset (GPIO3 chỉ có tác dụng chọn nguồn JTAG nếu eFuse STRAP_JTAG_SEL đã cháy; mặc định chưa cháy ⇒ bị bỏ qua) ✅.

### 3.5 USB-C & pin

| Mục | Theo sơ đồ | Đánh giá |
|---|---|---|
| USB không cấp ngược 12 V | VBUS_F → D6 → VSYS; không nối vào 5V-S/5V-R | ✅ |
| Cắm 12 V + USB cùng lúc | OR-ing diode (D4, D6, U6 BAT54C) | ✅ |
| ESD D+/D− | USBLC6-2SC6 | ✅ |
| PTC F1 | `SMD0805-110-24V` (❓ chưa tra hãng) | ⚠️ cần xác minh |
| TP4056 | TEMP nối GND (tắt NTC); R13 2,7 kΩ ⇒ 407–444 mA | ⚠️ Cell LiPo **phải có mạch bảo vệ PCM** (board không có IC bảo vệ pin; TP4056 không phải bảo vệ xả) |
| Nguồn vào VSYS | 5V-S →D4→ VSYS và VBUS_F →D6→ VSYS (hai diode OR); chân VCC của TP4056 nối vào nút VSYS (đã xem lại crop sơ đồ ngày 14/12) | ✅ 12 V xe và USB đều cấp được VSYS **mà không cần pin**; TP4056 sạc pin từ VSYS cho cả hai nguồn |
| Hao ắc quy | XL1509 EN nối GND ⇒ luôn bật, Iq 2–10 mA; SW1 chỉ cắt SY8089 | ⚠️ |

**Ước tính dòng (chỉ ước tính, chưa đo):**
- Nhàn rỗi, board cắm xe, ESP tắt (SW1 off): ≈ I_q XL1509 2–10 mA + TL431/phân áp ≈ 0,1 mA + rò ⇒ **≈ 3–12 mA @12 V**. 1 ngày ≈ 70–290 mAh. Dung lượng ắc quy Vision: ❓ chưa xác minh (con số "3–5 Ah" chỉ là mức chung cho xe tay ga nhỏ).
- Đang chạy (ESP32-S3 + TFT + sạc pin ~0,4 A @5 V): ước tính ≈ 50–250 mA @12 V.
⇒ **Rút jack khi không dùng.** Giải pháp phần cứng: nối EN của XL1509 qua công tắc/MOSFET P (load switch) hoặc thêm công tắc nguồn tay.

---

## 4. Ma trận kịch bản sự cố (FMEA rút gọn)

| # | Sự cố | Chiều ảnh hưởng | Bảo vệ hiện có | Còn rủi ro? | Hành động |
|---|---|---|---|---|---|
| 1 | Ngược cực 12 V | board | D1 (chặn); D2 (không dẫn <−20 V); cầu chì | C1 điện phân bị ngược áp | Đặt D1 trước C1 hoặc đổi C1 |
| 2 | Chập K–GND | board / xe | L9637D 60 mA, R34 R2512, D9 | Thấp | — |
| 3 | Chập K–+12 V | xe/board | L9637D chịu tới VS | Thấp | — |
| 4 | Chập CANH–CANL | board | HVD230 có current limit (theo datasheet), R33 | Chưa tra chi tiết | ❓ |
| 5 | CANH/CANL chạm +12 V / +24 V | board/bus | TVS 24 V không đủ cho 16 V abs max | **Cao** | Đổi chip/TVS |
| 6 | R33 gắn thêm vào CAN xe | bus xe | Không có | **Cao** | Jumper hở mặc định |
| 7 | ESD tay chạm J1 | board | TVS trên 12V, K, CAN; không có trên RST/BOOT/RX/TX | Trung bình | TVS nhỏ (5–6 V) trên các chân đó nếu dùng |
| 8 | Xung load dump | board | D2 600 W | **Cao** (không chịu 79–101 V) | Không rút/cắm khi máy nổ |
| 9 | Jump-start 24 V | board | D2, cầu chì | Mất cầu chì | — |
| 10 | 12V_ECU nối +12 V | board/ECU | PTC F2 | Bỏ qua cầu chì + TVS | Không nối |
| 11 | VREF/3,3 V kéo ngược ECU | ECU | R 100 Ω + kéo lên | Thấp–trung bình | Để hở |
| 12 | Hao ắc quy | xe | Không có | Trung bình | Rút jack |
| 13 | Vòng đất laptop–xe | board/PC | Không cách ly | Thấp | Dùng laptop chạy pin; không vừa sạc máy bằng lưới điện vừa nối xe |
| 14 | Cầu chì nhãn 2,5 A vs BOM 2 A | board | — | Sai nhãn | Thống nhất giá trị |

---

## 5. Cầu chì: so khớp

- Sơ đồ: `U17 = 2.5A/32V`.
- BOM 30/11: footprint `FUSE 0451002` ⇒ theo Littelfuse **0451002 = 2,0 A**; 2,5 A là `045102.5`.
- Tải kỳ vọng: board ~0,1–0,25 A + (khi bật 12V_ECU) ≤ F2 1,5 A hold ⇒ tối đa ≈ 1,75 A.
- Với cầu chì 2 A, dòng liên tục 1,75 A > 75 % định mức → dễ ngắt sớm khi nóng.
- **Khuyến nghị:** chọn một giá trị (`045102.5` = 2,5 A hoặc `0451002` = 2 A) và ghi **cùng giá trị** ở sơ đồ + BOM. Chưa tra đường cong thời gian–dòng cụ thể ❓.
- Phối hợp với PTC F2 (I_trip 3,0 A, I_hold 1,5 A): vì cầu chì (2–2,5 A) < I_trip của F2 (3 A), khi tải ECU quá dòng chậm thì **cầu chì có thể ngắt trước PTC**; PTC chỉ có tác dụng khi dòng nằm giữa 1,5 A và ~2 A. Đây là quyết định thiết kế (muốn PTC ngắt trước thì cầu chì phải ≥ 3 A, nhưng khi đó dây ngoài ít được bảo vệ hơn).

---

## 6. Kết quả theo đúng các câu hỏi đã đặt

1. **Cấp đúng 12 V xe + cắm USB nạp code + cắm K-line đúng chân → có hỏng ECU không?**
   Về phần cứng gần như **không** (K-line có giới hạn dòng, ESP32 và L9637D chạy 3,3 V, USB không cấp ngược 12 V). Nhưng: board **chưa được kiểm thử thực tế**, giao thức Vision **chưa xác minh**, nên cần làm đúng quy trình ở mục 7 và chỉ dùng lệnh **đọc**.
2. **ADS1115 có cần để test K-line?** Không. ADS1115 chỉ theo dõi ECU_BOOT/RST/VREF/RX qua cầu chia 33 k/10 k. K-line đi qua L9637D + UART. Đo 12 V dùng G2, pin dùng G1, dòng dùng INA219. Khi bring-up đầu: **không lắp U14, U18, U19 và MT3608 (U15)**.

---

## 7. Quy trình kiểm thử an toàn trên xe (K-line đầu tiên)

1. **Trên bàn** (chưa nối xe): cấp 12 V qua nguồn có giới hạn dòng (≈ 300 mA). Đo: 5V-R ≈ 5,0 V; 5V-S; 3,3 V; nóng cục bộ; K-line hở mạch ≈ 11–12 V (R34 kéo lên VS).
2. **Nạp firmware qua USB** khi chưa nối xe.
3. **Cắt các chân phụ:** chỉ nối **12V (J1.1/2)**, **GND (J1.3/4)**, **K (J1.7)**. Để hở J1.5, 6, 8, 9, 10, 11, 12.
4. **Thứ tự cắm:** GND → 12 V → K. Rút: K → 12 V → GND.
5. **Cầu chì inline** 1–2 A trên dây +12 V tại điểm lấy điện.
6. **Laptop chạy pin** khi nối xe + board; không sạc ắc quy xe bằng lưới điện cùng lúc.
7. Chỉ gửi lệnh **đọc** (không ghi, không reset, không bootloader).
8. Khi xong: **rút jack** (tránh hao ắc quy).
9. Ghi lại: điện áp K lúc nghỉ, khi truyền; nhiệt độ R34, XL1509, L9637D.

---

## 8. Danh sách việc cần sửa (ưu tiên)

| Ưu tiên | Việc | Lý do |
|---|---|---|
| P1 | R33 → jumper hàn hở mặc định | Tránh phá CAN bus xe |
| P1 | Quyết định chip CAN: đổi **TCAN3414** (đổi chân) hoặc giảm áp TVS & dùng listen-only; kéo TX_Can lên 3,3 V | HVD230 abs max 16 V |
| P1 | Thống nhất cầu chì 2 A vs 2,5 A (sơ đồ vs BOM) | Sai giá trị |
| P2 | Đưa D1 lên trước C1 (hoặc đổi C1 sang loại chịu ngược) | Cắm ngược cực |
| P2 | Cầu chì inline 1–2 A tại cáp | Dây ngoài board không được bảo vệ |
| P2 | INA219 26 V vs ~28,7 V đỉnh: thêm TVS hạ áp trên đường đo hoặc giảm V_clamp (VD SMBJ15CA nếu hệ không cần jump-start) | Vượt abs max trong xung |
| P2 | C2 470 µF/16 V → ≥ 25 V | Dự phòng XL1509 hỏng thông |
| P3 | Công tắc/MOSFET cắt XL1509 EN | Giảm hao ắc quy |
| P3 | TVS nhỏ trên ECU_RX/TX/RST/BOOT | ESD chân phụ |
| P3 | Xác minh F1 `SMD0805-110-24V` | Chưa có datasheet |
| P3 | Cell LiPo phải có PCM; cân nhắc IC bảo vệ pin trên board | TP4056 không bảo vệ xả |

---

## 9. Chưa xác minh (không được coi là sự thật)

- Giao thức ECU **Honda Vision**: chưa có bằng chứng; K-line chỉ là suy luận.
- Điện áp thực tế K-line, vị trí cắm chẩn đoán, điểm lấy +12 V trên Vision.
- Dung lượng ắc quy Vision.
- Chip SN65HVD230 thực tế lắp (hãng TI hay clone) → quyết định abs max 16 V hay ±36/40 V.
- F1 `SMD0805-110-24V`: datasheet hãng bán.
- Dòng hao thực tế của board (chỉ có ước tính).
- Đường cong thời gian–dòng của cầu chì 0451 và PTC F2 khi phối hợp.
- Chuẩn điện/EMC riêng cho xe máy (ISO 16750-2 loại trừ xe máy).
- INA219/ADS1115/USBLC6/TL431: đã dùng giá trị chung, chưa tra lại từng bản datasheet đúng hãng.
- Mọi kết quả: **chưa kiểm thử trên mạch thật**.

---

## 10. Nguồn

- ST L9637D, Doc ID 1765 Rev 8
- TI SN65HVD230 (SLOS346 Rev O); TI TCAN3414/TCAN332
- Vishay/Diotec SMF24CA, SMBJ18CA
- XLSEMI XL1509 Rev 2.6; Guorui XL1509 A1.0
- Silergy SY8089/8089A Rev 1.0B
- AOS AO4407A Rev 11.1 (03/2024), AO3407A Rev 5.1; Diodes BSS138K DS39383 Rev 5-2
- Littelfuse 0451 Nano2; 1812L Series PTC (06/2024)
- Aerosemi MT3608; NanJing Top Power TP4056; TI INA219
- Espressif ESP32-S3 TRM v1.8; Hardware Design Guidelines
- ISO 16750-2:2023 (phạm vi); ISO 7637-2:2011; Microchip DS00006186; Analog Devices "Low Quiescent Current Surge Stopper"
