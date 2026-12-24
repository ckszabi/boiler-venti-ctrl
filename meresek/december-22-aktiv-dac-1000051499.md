# December 22. – aktív DAC-szabályozás

Forrás: [Home Assistant előzmények, 1000051499.jpg](../.codex-attachments/8ea2c213-f8b4-403d-8a16-226ea64dc099/bea304cd-3382-4e7c-b75b-5778f56f5268/1000051499.jpg). A felhasználó szerint a DAC-szabályozás aktív volt. A képen a TECH által jelentett vízhő és alapjel, a helyi füstgázmérés és a TECH által jelentett ventilátorszázalék látszik. Az idők és görbeértékek képernyőről becsültek.

| Idő | Megfigyelés |
|---|---|
| Kb. 19:00 | Rövid 100%-os ventilátorjel, majd a füstgáz 210 °C környékére emelkedik. |
| Kb. 19:10–19:30 | A TECH alapjele 85 °C környékéről a felső 70-es tartományig lépcsőzik le. A ventilátor kb. 70%-ról rövid távon kb. 22%-ig csökken. |
| Kb. 19:30–20:30 | Többször visszaugrik a TECH alapjele 85 °C környékére. A ventilátor több ilyen szakaszban ismét kb. 70%-ot jelez. |
| Kb. 20:40–21:35 | A füstgáz kb. 170 °C-ról 125 °C környékére hűl. A TECH alapjel a felső 70-es tartományban marad. A ventilátor többnyire kb. 22–32%. |
| Kb. 21:35 | Újabb rövid 100%-os ventilátorjel után a füstgáz ismét 200 °C fölé emelkedik. Az esemény oka a képből nem igazolható. |

A jelmagyarázat külön kiírt értékei: TECH vízhő 80 °C, helyi füstgáz 226,8 °C, TECH alapjel 82,0 °C. Ezeket a kép nem rendeli egyértelműen időponthoz.

A visszaemelések okának ellenőrzéséhez az ESP számított alsó határa, a helyi DS18B20 vízhő, a döntés oka, az égési trend és az utolsó DAC-kérés szükséges. A képernyőképen nem látszik, hogy a vízoldali határ, az égési állapot változása vagy más feltétel váltotta-e ki a visszaemeléseket.

## Kiegészítés a helyi vízhővel és a döntési naplóval

Források: [helyi vízhő, 1000051502.jpg](../.codex-attachments/46c6379d-22ea-4091-8ef3-4407f1caa34d/b0d8dd3a-9043-49c8-b9a5-a7ce96a6ce91/1000051502.jpg), [számított alsó határ, 1000051501.jpg](../.codex-attachments/46c6379d-22ea-4091-8ef3-4407f1caa34d/d87dd216-5acf-4d11-a11f-5426256aa667/1000051501.jpg), [döntésnapló, 1000051500.jpg](../.codex-attachments/46c6379d-22ea-4091-8ef3-4407f1caa34d/fccf57ec-db18-496f-994f-8d364bd856d9/1000051500.jpg).

| Water-limit kezdete | Következő Observing-phase kezdete |
|---|---|
| 21:46:24 | 21:48:44 |
| 21:56:04 | 22:02:43 |
| 22:08:53 | 22:12:23 |

A helyi vízhő a késő esti szakaszban kb. 74 °C-ról 81 °C környékére emelkedik, a számított alsó határ kb. 76 °C-ról 83 °C-ra. A jelenlegi kód teljes 85 °C-os alapjelre vált és újraindítja a megfigyelést, ha az előző kérés az emelkedő alsó határ alá kerül. A `water-limit` felirat külön esetben pusztán a következő csökkentés tiltását is jelezheti. A három új megfigyelési szakasz összhangban van az alapjel-visszaadással. Az egyes DAC-parancsok pontos értékei és időpontjai ezeken a képeken nem szerepelnek.

A méréskor használt viselkedést a következő változat módosítja. Az emelkedő vízoldali határnál a szabályozó a szükséges alapjelet kéri, legfeljebb 85 °C-ot. Az égési megfigyelés folytatódik, és a következő normál lépés előtt a szabályozó kivárja a hőválasz idejét. A napló ezt `water-floor-raise` okként külön jelzi.
