# DFR1071: kazántól leválasztott mérési próba

Ez a csomag csak multiméterrel végzett asztali próbához való. A DAC VOUT és GND kapcsát sem a kazánhoz, sem más berendezéshez ne csatlakoztasd. A csomag nem kapcsolódik az árnyékalgoritmushoz.

## Bekötés

Az ESP-t áramtalanítva csatlakoztasd: DFR1071 `+` → D1 mini `3V3`, `-` → `GND`, `C` → `D1` (SCL), `D` → `D2` (SDA). A panel jelölését kövesd. A DAC kimeneti VOUT és GND csak a multiméterhez csatlakozzon.

## Telepítés

Másold a `dfr1071-teszt.yaml` fájlt az ESPHome eszköz fő YAML-ja mellé. A fő YAML legfelső szintjére írd:

```yaml
packages:
  dfr1071_test: !include dfr1071-teszt.yaml
```

Ha már van `packages:` rész, csak az alatta lévő sort add hozzá; ne hozz létre második `packages:` blokkot. Ha a fő konfigurációban már van I²C-busz, a csomag módosításra szorul. Ez a csomag az általad korábban bemásolt, I²C nélküli D1 mini-konfigurációra készült.

A fő konfigurációban a korábban megadott `on_boot` térkép, míg a csomagban lista. Az összevonásnál emiatt a csomag nullázása kimaradhat. A fő YAML `esphome:` része alatt alakítsd listává az eredeti indítási műveletet, a tartalmát megtartva:

```yaml
  on_boot:
    - priority: 800
      then:
        - component.update: egt_temperature
        - component.update: water_temperature
```

Az eszköznév és az `esphome:` többi beállítása maradjon a helyén. Ellenőrizd az ESPHome Validate által összevont konfigurációban, hogy az eredeti 800-as és a csomag -100-as prioritású `on_boot` művelete is szerepel. Ezután telepítés és ismételt, kazántól leválasztott multiméteres próba szükséges; a javítás működése még nem igazolt.

Az ESPHome-ban először Validate, majd siker esetén telepítés. A feltöltés újraindítja az ESP-t; a meglévő relék `ALWAYS_ON` beállítása és az újraindulás befolyásolhatja a szivattyúkat, ezért alkalmas, felügyelt időpontban történjen. A fő konfigurációt és az aktuális firmware-t nem módosítottuk.

## Mérési lépések

1. Az ESPHome naplóban az I²C-keresés során keresd a `0x58` címet. Ha nem található, ellenőrizd az áramtalanított bekötést.
2. A multimétert állítsd egyenfeszültségre (V DC, ha kézi tartományos, legalább 20 V-os mérési tartomány). Fekete mérőcsúcs a modul kimeneti `GND`, piros a `VOUT` kapcsán.
3. A Home Assistantban a Tech extension eszköznél keresd a **DAC teszt kért feszültség** beállítást. Induló értéke 0 V; ez a kért, nem a mért feszültség. Írd be sorban: 0, 1, 2, 5, 8, 9, 10 V. Minden lépésnél várj pár másodpercet, olvasd le és írd fel a tényleges értéket.
4. Mérd meg a kimenetet az ESP újraindítása alatt és után, majd külön tápvesztéskor és visszakapcsoláskor is. Az új program indulás után 0 V-ot kér, de az előtte és hiba esetén fellépő feszültség ismeretlen, és mérni kell. I²C-hibánál a kimenet megtarthat egy korábbi értéket; a kijelzett kérés nem bizonyítja a kimenetet.
5. Küldd el a kért és mért értékpárokat, valamint a naplót, ha hiba jelentkezik. A mérés után vedd ki az include sort, és ha már nincs rá szükség, töltsd vissza az eredeti konfigurációt. Ez ismét újraindítással jár.

## Megvalósítás és korlátok

### Első tényleges mérés

Az I²C-keresés megtalálta a 0x58-as címet, a kimenet pedig az 1–10 V között közölt mérési pontokat közel követte. A konkrét adatokat lásd: `meresek/dfr1071-feszultsegproba.csv`. A felhasználó első firmware-feltöltés után, illetve 10 V-os beállítás utáni áramtalanítás és visszakapcsolás után a HA-ban 0 V-ot, a műszeren kb. 5 V-ot észlelt. A HA-ban kézzel beállított 0 V esetén 0,01 V-ot mért. A fenti `on_boot` összevonás lehetséges magyarázat, nem igazolt hibaok. A DAC boot előtti és hiba alatti feszültsége ismeretlen, a nullás indulás nincs igazolva. A mérés továbbra is csak kazántól leválasztva végezhető.

A fő konfiguráció `on_boot` listává alakítása után a felhasználó beszámolója szerint a kimenet indítás után, kézi parancs előtt végig 0 V maradt. Ez az adott újraindítási próbára vonatkozó megfigyelés; a bekapcsolás minden átmeneti állapota és a különféle hibák viselkedése továbbra sincs igazolva.

A D1 mini resetpróbájánál az előzőleg 5 V-ra beállított kimenet a felhasználó mérése szerint 0 V-ra váltott, és utána is 0 V-on maradt. Az esetleges rövid átmenetek nem ismertek; a multiméter nem feltétlenül mutat rövid tüskéket. Ez nem igazolja a lefagyás, I²C-hiba vagy más hibák alatti viselkedést.

A D2/SDA adatvezeték levétele után, miközben a DAC továbbra is táplálást kapott, a felhasználó szerint a korábban kért 6 V megmaradt a kimeneten, akkor is, amikor a Home Assistantban 2 V-ot kért. Az adatkapcsolat helyreállása utáni viselkedés még nem ismert. Ez a konkrét vezetékmegszakítási próba nem bizonyítja minden ESP-lefagyás és DAC-hiba viselkedését.

A felhasználó új 0–10 V közötti kalibrációs pontokat közölt: `meresek/dfr1071-tech-kalibracio.csv`. A feszültségek HA-ban kért értékek, a fokok a TECH kijelzett alapjelei; a 0 V-hoz 65 °C tartozik. Az alapjelek közötti átváltási küszöbök és a TECH bemenetén ténylegesen mért feszültségek nem ismertek. Éles átalakításhoz és hibaészleléshez önmagukban e pontok nem elegendők.

Az ESPHome `gp8403` komponense hivatalosan GP8403/GP8413 típust nevez meg. A GP8211S-t a tesztben GP8413-ként használjuk, mert a DFRobot saját könyvtárában mindkettő közös 15 bites I²C-kódot használ, és az első csatornán ugyanazt a regiszterformátumot írja. Ez forráskód-összehasonlításon alapuló kompatibilitási következtetés, nem a gyártó vagy az ESPHome által erre a párosításra garantált támogatás. A tényleges kimenetet és átmeneti állapotokat még nem mértük.

Források: https://wiki.dfrobot.com/dfr1071/ ; https://github.com/DFRobot/DFRobot_GP8XXX ; https://esphome.io/components/output/gp8403/
