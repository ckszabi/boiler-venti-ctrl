# TECH CS-882 – füstgázalapú ventilátorszabályozás

**Projektátadási és követelményspecifikáció**  
**Állapot:** 2026. december 3. – tervezés és előzetes bemenetvizsgálat  
**Cél:** a projekt folytatása ChatGPT Work / Codex környezetben, a korábbi döntések megőrzésével.

## 1. Projektcél

A meglévő faelgázosító kazán gyári ventilátorszabályozásának kiegészítése füstgáz-hőmérséklet alapján, a TECH vezérlő cseréje és a ventilátor hálózati áramkörének módosítása nélkül.

A gyári Sigma algoritmus a kazánvíz aktuális és kért hőmérséklete közötti különbség alapján modulálja a ventilátort. A kiegészítő ESP a TECH dokumentált 0–10 V analóg bemenetén keresztül módosítaná a kért vízhőmérsékletet, így közvetetten befolyásolná a ventilátor teljesítményét.

A fejlesztés célja a tartósan magas füstgáz-hőmérséklet és az ezzel összefüggő kéményveszteség mérséklése. Stabil égés közben a 190–200 °C körüli füstgáz-hőmérséklet vizsgálati cél, nem igazolt optimális érték. Az alacsonyabb füstgáz-hőmérséklet önmagában nem bizonyít jobb hatásfokot; az égés minőségét, a CO-képződést és az üzemi feltételeket is figyelembe kell venni.

## 2. Meglévő rendszer

| Elem | Adat / állapot |
|---|---|
| Kazán | Buderus Logano S171, 30 kW, faelgázosító |
| Kazánvezérlő | TECH CS-882 |
| Firmware | 1.1.11 |
| Szervizmenü | A felhasználó 2026. december 4-én sikeres belépést jelzett a saját vezérlőjén, `0000` beállítással. |
| Puffertartály | 800 liter |
| Visszatérővédelem | VTC512, 70 °C |
| UART-adatgyűjtő | Külön ESP8266 D1 mini, egyedi Arduino C++ kód |
| UART | Csak olvasás; korábban 9600 baud szerepelt, a forráskódban ellenőrizendő |
| Szabályozó ESP | A megadott ESPHome YAML szerint ESP8266 D1 mini (`esphome-web-6bc0d1`). Ez olvassa a két helyi szenzort, és natív API-n kapcsolódik a Home Assistanthoz. |
| Füstgázmérés | K-típusú termoelem, MAX31855. SPI CLK D5, MISO D6, CS D8. A jelenlegi lekérdezési idő 10 s. |
| Helyi vízhőmérés | DS18B20, 1-Wire D7. A jelenlegi lekérdezési idő 20 s. A fizikai elhelyezés tisztázandó. |
| Meglévő relék a szabályozó ESP-n | HMV D4 és puffer D3. A HMV-relét a jelenlegi firmware helyi logikája kezeli. |
| Adatgyűjtés | Home Assistant, meglévő hőmérsékleti és TECH-adatok |
| Analóg bemenet | 0–10 V, megléte és aktiválhatósága a felhasználó által igazolva |
| Analóg bemenet jel nélkül | Aktivált bemenetnél a kért hőmérséklet 65 °C-ra esett (megfigyelt minimum) |

Az ESPHome YAML és a Home Assistant MQTT-értelmezése rendelkezésre áll. A külön UART-olvasó Arduino-forrása még hiányzik.

## 3. Korábbi megfigyelések és döntések

- A füstgáz-hőmérséklet a Home Assistant grafikonján tartósan 220–235 °C körül is alakult, miközben a ventilátor gyakran 70%-on működött.
- A ventilátor leszabályozása elsősorban a kazánvíz célhőmérsékletének megközelítésekor jelentkezett; a füstgáz-hőmérséklet nem része a jelenlegi gyári szabályozási körnek.
- Korábban hivatkozott gyári névleges adatok: 188 °C füstgáz-hőmérséklet, 20,4 g/s füstgáztömegáram, 70%-os ventilátorbeállítás. Ezeket a pontos kazánváltozat gyári dokumentációjában újra ellenőrizni kell, ha számítási alapként használjuk.
- A fix maximális ventilátorteljesítmény csökkentése nem megfelelő: a felhasználó tapasztalata szerint begyújtáskor nem biztosít elegendő elszívást.
- A TECH EU-81 / EU-880 zPID vezérlőcsere gazdasági okból elvetve. A korábban talált árak nagyságrendileg 1 370–2 947 lej voltak; kompatibilitásuk sem volt igazolt.
- A dokumentálatlan, visszafejtett UART/RS írási protokoll nem elfogadható aktív kazánvezérlésre. A meglévő UART marad csak olvasható.
- Nem kívánunk a ventilátor 230 V-os áramkörébe beavatkozni.
- A tényleges, néhány százalékos tüzelőanyag-megtakarítás házilag nehezen mérhető; nem tekintjük bizonyítottnak.
- A kiválasztott irány a dokumentált 0–10 V analóg bemenet és az eredeti TECH Sigma szabályozás megtartása.
- A felhasználó ESP-hiba esetén 10 V-os tartalékjelet szeretne, nem 0 V-ot. Ennek megfelelő üzemi hatását és hibabiztos hardverét még igazolni kell.
- A két ESP megtartása MQTT-kapcsolattal előnyösebb a működő Arduino UART-kód átírásánál. A helyi szenzorok és az MQTT-adatok összehasonlítása kalibráció céljából megtartandó funkció.

## 4. Kiválasztott architektúra

```mermaid
flowchart TD
    TECH[TECH CS-882] -->|Csak olvasható UART| D1[D1 mini / Arduino C++]
    D1 -->|MQTT, kiegészítő adatok| ESP[Szabályozó ESP / ESPHome]
    K[K-típusú termoelem] --> ESP
    DS[DS18B20 vízhőmérő] --> ESP
    ESP -->|I2C| DAC[GP8403 DAC - jelölt]
    ESP -->|Ellenőrzött életjel| WD[Független hardveres watchdog]
    DAC --> SEL[Váltórelé / jelkiválasztás]
    WD --> SEL
    REF[Független 10 V tartalékforrás - tervezett] --> SEL
    SEL -->|0-10 V| TECH
    TECH -->|Gyári Sigma| FAN[Ventilátor]
    D1 --> HA[Home Assistant]
    ESP -->|ESPHome API, helyi szenzorok| HA
    HA --> CAL[Helyi és TECH idősorok összehasonlítása]
```

A szabályozó ESP helyben dolgozik, a Home Assistant vagy az MQTT broker nem szükséges a hőmérsékletek méréséhez és a számítások elvégzéséhez. Az aktív, hálózat nélküli beavatkozás azonban csak a megfelelő mérések és gyári üzemmódok ellenőrzése után engedhető meg.

### 4.1. D1 mini – meglévő UART-olvasó

A működő Arduino C++ megoldást meg kell őrizni. Nem kell ESPHome-ra portolni. Szükség esetén MQTT-publikálással bővítendő, a jelenlegi adatgyűjtés megtartásával.

MQTT-n felhasználandó adatok:

| Adat | Felhasználás |
|---|---|
| TECH aktuális kazánvíz-hőmérséklete | DS18B20 összehasonlítás, kalibrálás, megfigyelés |
| TECH kért vízhőmérséklete | Analóg bemenet válaszának ellenőrzése |
| Ventilátor vezérlési értéke (%) | Sigma viselkedésének elemzése, visszaellenőrzés; nem feltétlenül tényleges fordulatszám |
| Kazán üzemállapota | Elemzés és – csak megfelelő frissesség esetén – kiegészítő üzemi információ |

Ajtóállapot és riasztás nem érhető el az MQTT-adatok között. Sorszám nem követelmény.

2026. december 3-án a `homeassistant.local:1883` brokeren egy 55 másodperces, csak olvasási megfigyelésben 57 topic jelent meg a `Tech controller 1` ág alatt. A projekthez kapcsolódó minták:

| MQTT-topic | Kapott érték | Értelmezés a jelenlegi Home Assistant YAML szerint |
|---|---:|---|
| `Tech controller 1/Port_1/Measured central heating temperature` | `750` | 75,0 °C, a Home Assistant 0,1-del szoroz |
| `Tech controller 1/Port_1/Set central heating temperature` | `85` | 85 °C, közvetlen °C-érték. A Home Assistant sablonja 55–100 °C közötti értéket fogad el. |
| `Tech controller 1/Port_1/Blower fan speed` | `70` | 70% ventilátorvezérlési érték |
| `Tech controller 1/Port_1/Driver status (1)` | `2` | `run` |
| `Tech controller 1/Port_1/Standby` | `0` | A megadott YAML nem rendelt hozzá értelmezést. |

A `Driver status (1)` leképezése a YAML-ban: `0 → none`, `2 → run`, `30 → manual_run`, `31 → ignition`, `33 → disabled`, `80 → sustain`. Minden más egész kód `unknown <kód>`. A táblázatban szereplő payloadok számszerűek, mérési időbélyeg nélkül érkeztek, és a megfigyelt üzenetek egyike sem volt `retained`. A két megfigyelt mért fűtővíz-üzenet beérkezése között 17,3 másodperc telt el. A Home Assistantban a hőmérsékletek és a ventilátorérték `expire_after` beállítása 120 másodperc, az üzemállapoté 200 másodperc. Ezek a fogadáshoz kapcsolódó Home Assistant-beállítások. A minták tényleges kora és a publikálási feltételek továbbra is tisztázandók.

Az ugyanaznap végzett ötperces megfigyelés a `Tech controller 1/#` előfizetésen 748 üzenetet és 70 különböző topicot adott (`Port_1`: 52, `Port_2`: 18). Egyetlen fogadott üzenet sem volt `retained`. Az alábbi nevek a `Tech controller 1/Port_1/` előtag után értendők.

| Topic | Üzenetek | Megfigyelt értékek | Két egymást követő beérkezés közti idő |
|---|---:|---|---:|
| `Measured central heating temperature` | 15 | `770`, `780`, `790` (77,0–79,0 °C) | 6,4–41,8 s |
| `Set central heating temperature` | 9 | `85` (85 °C) | 4,1–63,5 s |
| `Blower fan speed` | 6 | `70`, `61` (%) | 26,0–77,8 s |
| `Driver status (1)` | 6 | `2` (`run`) | 14,6–68,6 s |
| `Standby` | 13 | `0` | 6,8–47,0 s |
| `Pump mode` | 7 | `0` (`house heating` a HA-sablon szerint) | 10,3–94,1 s |
| `Pump operating mode` | 4 | `2` (jelentése ellenőrizendő) | 26,0–143,0 s |
| `Buffer pump` | 3 | `1` | 52,3–201,8 s |

A `Pump mode` és a `Pump operating mode` külön topicok, és ebben a mintában különböző értékeket hoztak. A Home Assistant YAML a `Pump mode` értékét értelmezi. A `Driver status` és a `Driver status (1)` szintén külön topicok. A `Port_1/Driver status` végig `0` értéket küldött.

Az ötperces minta a beérkezések változó ütemét mutatja. A kazánvíz-adatok tényleges mérési ideje továbbra is ismeretlen, és a mintában csak a `run` üzemállapot jelent meg.

**Fontos:** az MQTT a legutóbbi rendelkezésre álló adatot továbbíthatja, de az akár percekkel korábbi is lehet. A beérkezés ideje nem azonos a mérés idejével. A késve érkező vagy retained üzenet nem tekinthető automatikusan aktuálisnak. Ha a mérés időpontja nem áll rendelkezésre, az adat használható trendekhez, de a pontos időbeli összehasonlításhoz és aktív üzemállapot-alapú döntéshez korlátozottan alkalmas.

### 4.2. Szabályozó ESP – helyi érzékelők

- A K termoelem adja a füstgáz-hőmérsékletet.
- A DS18B20 adja a helyi vízhőmérsékletet. Tisztázandó, hogy pontosan a kazán előremenőjén, érzékelőhüvelyben vagy más helyen mér-e.
- Ugyanez a meglévő ESP8266 végzi majd a kazán kiegészítő szabályozását. A szabályozási számításhoz a két érzékelő helyben elérhető értékeit használja. A vízhőmérsékletek összevetéséhez a Home Assistant meglévő idősorait használjuk.
- A TECH-adatok kiegészítők; a közvetlen szabályozási számítás nem függhet perces MQTT-késleltetéstől.
- A vezérlő a Home Assistant nélkül is tudjon mérni, számolni és megfelelően kezelni a hibákat.
- A meglévő K termoelem és DS18B20 integrációját meg kell tartani, nem új szenzorokat telepíteni, ha azok alkalmasak.

## 5. A szabályozási algoritmus terve

Az ESP a TECH kazánvíz-alapjelén keresztül, kis lépésekben korlátozza az égést. A TECH a tényleges kazánvíz és a célérték különbségéből szabályozza a ventilátort. A gyári Sigma beállítása határozza meg, mennyivel a célérték alatt kezdődik a lassítás. A célérték túlzott leengedése idő előtti parázstartáshoz vezethet. [Buderus üzemmódok, 24. oldal](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=24) · [Sigma, 27. oldal](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=27)

**Kötelező működési feltétel.** Az aktív égési szakaszban a kiegészítő szabályozás a jóváhagyott maximális kazánvíz-hőmérséklet alatt csak a gyári Sigma folyamatos ventilátortartományát használhatja. Az ESP alapjelcsökkentése és jelváltása nem idézhet elő ventilátorleállást vagy parázstartást a maximum alatt. A gyári védelmeknek minden állapotban elsőbbségük van. Kivétel (felhasználói döntés, 2026-12-31): a megerősített leégés végén, amikor a füstgáz már alig melegebb a víznél, az ESP szándékosan parázstartásba vezeti a TECH-et (lásd a 2026-12-31-i bejegyzést).

### 5.1. Bemenetek és korlátok

| Jel | Jelentés |
|---|---|
| `T_flue` | A helyi termoelem rövid ablakon szűrt füstgáz-hőmérséklete. A szenzorhibát és a minta korát külön kell ellenőrizni. |
| `T_water` | A helyi DS18B20. Az árnyéküzemben korrekció nélkül használjuk. Az esetleges korrekció alapja a helyi és a TECH idősorainak összevetése. |
| `T_base` | A külső optimalizálás nélküli, a készüléken ellenőrzött kazánvíz-alapjel. Az aktív csökkentés feltétele, hogy ez a jóváhagyott üzemi maximum legyen. |
| `T_min_operating` | Az adott üzemhez igazolt alsó célérték. A feszültségbemenet alsó végpontja ettől eltérhet. |
| `delta_keep` | Szigorúan pozitív különbség, amellyel a tényleges TECH-vízhőmérséklet felett marad az alapjel. Értékét a parázstartási határ és a folyamatos ventilátorműködés alapján kell igazolni. |
| `margin` | Konzervatív ráhagyás a DS18B20 esetleges alulmérésére, az analóg alapjel bizonytalanságára és a víz melegedésére a mintavétel és a visszaadás teljes reakcióideje alatt. |
| `max_reduction` | A jóváhagyott maximális célértékcsökkentés az eredeti alapjelhez képest. |

A ciklusonként érvényes alsó határ:

```text
T_floor = max(T_min_operating, T_water + delta_keep + margin, T_base - max_reduction)
```

Az alsó határhoz a legkisebb olyan beállítható TECH-célértéket választjuk, amely eléri a számított értéket. Ha a gyors vízmelegedés miatt az alsó határ a jelenlegi kért érték fölé emelkedik, az ESP megszünteti a korlátozást és visszaáll az igazolt alapjelre. Ha az alsó határ eléri vagy meghaladja az alapjelet, nincs csökkentési tartalék.

A vízoldali feltételt minden friss helyi vízmintánál, a füstgázszabályozás várakozási idejétől függetlenül vizsgáljuk. A csökkentett alapjelet csak addig szabad tartani, amíg az a becsült legmagasabb tényleges kazánvíz-hőmérséklet felett marad a visszaadás befejezéséig. Ha ez a tartalék elfogyhat, az igazolt teljes alapjelet még a határ átlépése előtt vissza kell adni. Az utólag észlelt `sustain` vagy 0% ventilátorérték sikertelen próbát jelez. A késve érkező MQTT-adat erre utólagos ellenőrzésként használható.

### 5.2. Egy szabályozási ciklus

1. A ciklus az eredeti alapjelről indul. A korlátozás feltétele az érvényes és friss helyi minták, az engedélyezett vízhőmérséklet-tartomány, a stabil égés és a kézi engedély. A szenzorértékek frissességét a legutóbbi sikeres helyi mérésből kell meghatározni.
2. Tartósan a füstgázsáv felső határa fölött egyetlen igazolt TECH-célértéklépést csökkentünk, amennyiben az új érték legalább `T_floor`. Első árnyékszámításhoz a vizsgálati sáv 190–200 °C, a kimenet az igazolt égési és üzemi tartományok megállapításáig számított marad.
3. A sávban tartjuk az aktuális célértéket. Tartósan a sáv alsó határa alatt, igazolt stabil égés mellett egy lépést visszaemelünk `T_base` felé. A leégésre utaló vagy egyéb bizonytalan állapot teljes visszaadást jelent.
4. Két normál lépés között megvárjuk a TECH és a füstgáz válaszát. A határon elutasított lépéseket nem halmozzuk. Az égési állapot vagy egy korlát megváltozásakor a visszaadás a lépésközi várakozásnál magasabb prioritású.
5. A mért feszültség–célérték táblából választunk olyan feszültséget, amely a kiválasztott TECH-célértéket adja. Az ismert tartományon kívül nincs extrapoláció. Ha a köztes pontok lépcsősek, a stabilan működő feszültségtartományt használjuk minden igazolt célértékhez. Az állapot és a feszültség az árnyéküzemben naplóbejegyzésként jelenik meg.

### 5.3. Engedélyezés és visszaadás

| Helyzet | Viselkedés |
|---|---|
| Indítás, begyújtás, újrarakás, leégés | Gyári működés. Az első aktív próbában a felhasználó csak stabil égésnél engedélyezheti a korlátozást, és újrarakás előtt visszaadja a vezérlést. |
| Stabil égés, ellenőrzött tartomány | Csak a jóváhagyott sávban és a fenti lépések szerint. |
| Szenzorhiba, érvénytelen vagy elavult helyi minta, ismeretlen állapot, kizárási határ elérése | Azonnali visszaadás a validált gyári működésnek. A gyári túlmelegedésvédelem és szivattyúvezérlés független marad. |
| Az ESP, DAC vagy kimenet hibája | Az aktív próba feltétele a 10. szakasz független visszaállásának sikeres ellenőrzése. |

A TECH MQTT `run` állapota és a füstgáz trendje kiegészítő információ. A rendelkezésre álló adatokból az ajtónyitás és az újrarakás megbízhatóan nem igazolt. Az első aktív próba felügyelt, az automatikus újraengedélyezés tiltott. A magas füstgáz-hőmérséklet a korlátozás kérése, önmagában nem engedély.

### 5.4. Mit kell meghatároznunk a mérésekből?

- A 0–10 V bemeneti pontok, a kijelzett célérték lépésköze, a reakcióidő, valamint a jelkimaradási viselkedés.
- A tényleges Sigma-csökkentési tartomány és a még elfogadható minimum-ventilátorviselkedés. A 0–10 V leképezés önmagában ehhez kevés.
- A vízoldali ráhagyás, a maximális csökkentés és a két lépés közti idő. Árnyéküzemben külön ellenőrizzük a sávon belüli tartást, a tartósan magas füstgázat, a gyorsan melegedő vizet, a hiányzó mintát és a fázisváltást.
- Az aktív próba feltétele annak igazolása, hogy az alkalmazott alapjel és a visszaadási átmenet a maximum alatt végig a folyamatos ventilátortartományban marad. Külön ellenőrizendő az ESP, a DAC és a jelvezeték hibája. Ha valamelyik ilyen hibánál a TECH 65 °C-ra esik vissza meleg kazánvíz mellett, a jelút még nem teljesíti a követelményt.

A [helyi kazánszimulátor](kazan-szimulator.html) kilenc forgatókönyvet tartalmaz: stabil égés, gyors vízmelegedés, begyújtás, újrarakás, leégés, rövid füstgázkiugrások, szenzorkiesés, szenzorkiesés utáni visszatérés és analóg jelszakadás. A hőgörbék, a Sigma válasza és a célértéklépések modellparaméterek. A szimulátor egyes helyzeteket előre jelzett égési fázisként kapja meg. Az ESPHome árnyékkódja jelenleg csak a helyi hőmérsékletekből kijelölt megfigyelési ablakot ismeri. A szimulátor az analóg feszültségre még nem ad előrejelzést.

2026. december 5-én a szimulátorban külön állítható lett a begyújtási ventilátorteljesítmény és az üzemi maximum. A kilenc forgatókönyv és 27 beállítási kombináció mindhárom ventilátorprofillal lefutott (70/70, 100/70, 100/100, begyújtás és üzem sorrendben). A stabil égés alapbeállítású modelljében az üzemi maximum 70-ről 100%-ra emelésével a füstgázcsúcs 234-ről 273 °C-ra nőtt. Ezek szimulált értékek. A Buderus szerelési útmutató külön szervizmenü-paramétereket ír a begyújtáshoz, és 70% ventilátorteljesítményt ad meg a 30 kW-os változat névleges műszaki táblázatában. [Begyújtás, 25. oldal](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=25) · [Műszaki adatok, 40. oldal](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=40)

A felhasználó a saját CS-882 1.1.11 vezérlőjén nem talált külön állítható begyújtási ventilátorszázalékot. A szimulátor begyújtási csúszkája ezért hipotetikus modellparaméter. Az üzemi maximum és a begyújtás alatti tényleges ventilátorparancs kapcsolata ezen a készüléken még tisztázandó.

A megosztott Home Assistant-előzményben a TECH `Blower fan speed` értéke röviden eléri a 100%-ot. A felhasználó pontosítása szerint ezek a csúcsok nyitott tüzelőajtónál jelentkeznek. A gyári kézikönyv szerint ilyenkor az ajtókapcsoló maximális elszívást kapcsol be. A szimulátorban az ajtónyitás külön állapot, 100%-os ventilátorparanccsal. Az ajtónyitás időtartamai modellértékek. [Buderus szerelési útmutató, 23. oldal](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=23)

A leghosszabb szakaszokon kb. 70% látható, a második égés közben egy ideig kb. 61%. A második leégésnél kb. 23:15 után újra 70%, és ezen marad kb. 01:25-ig, miközben a füstgáz nagyjából 160 °C-ról 80 °C-ra hűl. A jobb szélen 0% ventilátorérték látszik, 67 °C víz- és 77,5 °C füstgáz-hőmérséklet mellett. A képernyőképről becsült időpontok és értékek a leégési vizsgálat kiindulópontjai. A ventilátorérték a TECH által jelentett vezérlési érték.

## 6. Kötelező funkció: helyi és MQTT-adatok összehasonlítása, kalibráció

A DS18B20 és a TECH saját vízhőmérője közötti eltérés, késleltetés és hőmérsékletfüggés vizsgálata önálló, megtartandó fejlesztési funkció. A cél a helyi hőmérsékletmérés megbízhatóságának értékelése, nem a TECH gyári érzékelőjének átállítása.

A felhasználó egész napos megfigyelése szerint a helyi DS18B20 és a TECH-olvasó által MQTT-re küldött kazánvíz-hőmérséklet egész °C-ra kerekítve egyezett. Tized °C-os felbontáson volt eltérés. Ez az egész fokos egyezés a megfigyelt időszakra vonatkozik. Az eltérés nagysága, iránya és a mérési késés a teljes felbontású idősorok összevetésével állapítható meg. Ebből a megfigyelésből egyelőre nem vezetünk be korrekciót.

### 6.1. Adatgyűjtés

A Home Assistant History már tartalmazza a helyi `Water Temperature` és `Exhaust Gas Temperature` ESPHome-adatokat, valamint a TECH MQTT-ről érkező `Boiler Measured Temperature` adatát. A megosztott grafikon lehűlési szakaszán a két vízhőmérséklet-görbe közel együtt halad. Számszerű összehasonlításhoz a meglévő idősorok időbélyeges értékeit használjuk. Az MQTT-mérés pontos időpontja továbbra is ismeretlen.

### 6.2. Kalibrációs elv

1. Azonos vagy megfelelően időben illesztett mérések kiválasztása.
2. A `T_water_tech - T_water_local` eltérés kiszámítása.
3. Az eltérés vizsgálata stabil hőmérsékletnél, felfűtéskor és lehűléskor.
4. Állandó offset, esetleges hőmérsékletfüggő eltérés és szenzorkésleltetés becslése.
5. A kalibrációs modell ellenőrzése más égési ciklusokon.
6. Csak validált korrekció használata, dokumentált határok és bizonytalanság mellett.

Ha nincs megbízható mérési időbélyeg, a perces MQTT-késés miatt a változó hőmérsékletű szakaszokból nem szabad automatikus offsetet tanulni. Ilyenkor a tartósan stabil hőmérsékletű szakaszok vizsgálata és a kézi validáció lehet az első megoldás. A DS18B20 és a TECH érzékelő fizikai mérési helye közötti eltérés nem feltétlenül kalibrációs hiba.

A kalibráció első lépése a meglévő idősorokon végzett offline elemzés. Az alkalmazott korrekció később külön jóváhagyható.

### 6.3. Meglévő Home Assistant-entitások

A felhasználó a meglévő Home Assistant-entitásokat és grafikonokat használja. A mérési szakaszhoz külön diagnosztikai entitás vagy ESPHome-csomag nem szükséges.

A valódi analóg kimeneti feszültség csak külön visszamérés esetén nevezhető mért értéknek; a DAC-nak küldött érték önmagában parancs.

## 7. MQTT-kimaradás és adatminőség

| Helyzet | Tervezett reakció |
|---|---|
| Friss, időben illeszthető MQTT-adatok | Diagnosztika és kalibráció; az adat felhasználható a megengedett kiegészítő ellenőrzésekhez |
| Késve érkező MQTT-adatok | Nem közvetlen szabályozási bemenet; elemzésre használhatók, ha megfelelően jelöltek |
| MQTT-kapcsolat megszakad | Helyi mérés és számítás folytatódik; kalibráció tanulása felfüggesztve |
| MQTT nélkül, validált helyi működés | Korlátozott aktív optimalizálás csak akkor, ha a szükséges üzemi feltételek helyben vagy gyárilag garantálhatók |
| MQTT nélkül, bizonytalan üzemállapot vagy kalibráció | Aktív optimalizálás tiltása, igazolt alapjel |
| MQTT visszatér | Régi/retained minták nem írják felül a friss helyi állapotot; friss adatok és átmenet ellenőrzése |
| Helyi szenzorhiba vagy érvénytelen mérés | Optimalizálás letiltása, igazolt tartalékjel |

Nem kell sorszámot bevezetni kizárólag az MQTT miatt. Ha lehetséges, a mérési időbélyeg támogatása sokkal hasznosabb a kalibrációhoz. A felhasználó nem adott meg elfogadható maximális adatkésést, ezért azt a tényleges publikálási ciklus és a mérések alapján kell meghatározni.

## 8. 0–10 V bemenet: ismert eredmények és nyitott kérdések

Az automatikus DAC-csomaghoz a fő ESPHome YAML meglévő `packages:` részében ebben a sorrendben szerepeljen a számítás és a kimenet:

```yaml
packages:
  tech_boiler_shadow: !include kazan/tech-boiler-shadow.yaml
  tech_boiler_dac: !include kazan/tech-boiler-dac.yaml
```

A teljes [kazan almappát](kazan/) másold a fő YAML mellé az ESPHome könyvtárába. Az automatikus csomagra váltáskor távolítsd el a `dfr1071-teszt.yaml` hivatkozását, mivel a két csomag ugyanazokat az I²C-lábakat és DAC-ot használja. Az ESPHome Device Builderben a fő eszközkonfigurációt validáld.

A Home Assistant a két csomag entitásait az ESPHome alatt külön **Kazánszabályozó** aleszközbe rendezi. A meglévő DHW vezérlés és a közös nyers hőmérők a fő készülékhez tartoznak. Az aleszköz `relation: child` beállítása ESPHome 2026.11-től használható. Frissítés után ellenőrizd a korábban bekötött kazánentitásokat a HA irányítópultjain és automatizálásaiban.

A HA-ban a **Kazán automatikus DAC** kapcsoló alapértéke BE. Az ESP újraindításkor visszaállítja a mentett BE vagy KI állapotot. Bekapcsolt állapotban az első használható döntésig vár a DAC-paranccsal. A tervezett alapjel és a hozzá számolt feszültség kikapcsolva is látható, ha a döntéshez szükséges adatok érvényesek. Az utoljára kiküldött kérés külön entitásokon jelenik meg és az ESPHome naplóba is bekerül. Ezekhez fizikai visszamérés vagy TECH MQTT-visszaigazolás még nem kapcsolódik.

A köztes alapjelekhez a szoftver a 0–10 V-os HA-parancsokhoz tartozó TECH-leolvasások között interpolál. A 85 °C-os üzemi alapjelhez számolt 9,5 V becslés, amelyet az automatikus próba előtt kézi üzemben ellenőrizni kell a TECH kijelzőjén. Leégéskor a meglévő „Alapjel követi a vízhőt” logika lépcsőz lefelé a vízoldali határig, amíg az erre jogosító feltételek fennállnak.

A HA **Kazán normál lépések várakozása** beállítása adja a füsthőeltérés megerősítési idejét és a két normál alapjellépés közötti minimumot, beleértve a leégési csökkentést. Ez állítható minimum (20–120 s), nem fix ütem: letelte után csak akkor jön lépés, ha a mérések indokolják. Megmarad a mentett érték; új telepítésnél 40 s az alapérték. Nincs külön fix 70 s-os várakozás. A vízoldali védelem és a szenzorhibák ellenőrzése továbbra is másodpercenként fut, a normál várakozástól függetlenül.

Ha a vezérlő megerősített leégés (`both-cooling`) miatt már csökkentette az alapjelet, a leégés végén vagy a megfigyelési ablak elhagyásakor nem adja vissza a teljes alapjelet: megtartja az elért alacsony értéket (`fade-end-hold`). A vízoldali alsó határ ekkor is emelheti a kérést. Ha a szűrt füsthő legalább 20 °C-kal a leégés alatti mélypont fölé emelkedik, a vezérlő ezt új tüzelésnek veszi, és visszaadja a teljes alapjelet (`reload-release`), hogy a Sigma erős begyújtási huzatot adhasson. A 20 °C próbaérték: a december 24-i délutáni naplóban a leégés utáni rövid visszapattanás kb. 7 °C volt. Szenzorhiba vagy hiányzó minta továbbra is azonnal visszaadja a teljes alapjelet.

### 2026-12-27 – Leégésfelismerés saját visszaszabályozás mellett

A korábbi változat minden másodpercben törölte a még meg nem erősített leégési trendet, ha a kért alapjel kevesebb mint a beállított Sigma-sávval (alapértelmezés 8 °C) volt a vízhő fölött. Emiatt 77–85 °C-os kazánvíznél, illetve a vezérlő saját alapjelcsökkentése után a leégés felismerése késett vagy elmaradt. A C++ visszajátszás három tesztje ezt mutatta.

Az új változat folyamatosan figyeli a trendet. A Sigma-sáv a döntéseket korlátozza, a megfigyelést nem:

- Ha a saját csökkentés vitte a Sigmát a visszaszabályozási sávba, és a füsthő esik, a vezérlő lépésenként visszaemeli az alapjelet, amíg a teljes ventilátorigény vissza nem áll.
- Leégésgyanú (`suspected-fade`) és megerősítés (`both-cooling`) csak teljes Sigma-igény mellett jöhet létre, így a saját visszaszabályozás okozta hűlés nem számít leégésnek.
- Megerősített együttes hűléskor a vezérlő a beállított minimum várakozással lépésenként csökkent a vízoldali határig.

A javítás C++ szintetikus próbáiban és a szimulátorban ellenőrzött; valós kazánüzemben még nem.

### 2026-12-27 – Előretekintő csökkentés emelkedő füsthőnél

A korábbi magas-hő ág csak akkor csökkentett, ha a szűrt füsthő a lépésköznyi ideig (alapérték 40 s) a cél + 5 °C fölött volt, és akkor is 1 °C-ot. A naplózott csúcsok előtt a füsthő 4–16 °C/perccel emelkedett, és a cél átlépése után 2–9 perccel tetőzött, ezért ez a reakció rendszerint későn jött.

Az új ág a szűrt füsthő 30 másodperces ablakokban mért emelkedési sebességéből 3 percre előrebecsül. Ha a füsthő már a beállított cél fölött van, legalább 1 °C/perccel emelkedik, és a becslés a cél + 5 °C fölé esik, a vezérlő megerősítési idő nélkül csökkent (`anticipate-lower`). A lépés 1 °C, illetve 2 °C, ha a becslés a cél + 15 °C fölé esik. A lépések közötti minimum idő, a 120 másodperces égésfigyelés és a vízoldali alsó határ változatlanul érvényes; az előretekintés ezeket nem kerüli meg.

A december 24-i délutáni napló visszajátszásában a 13:25-ös, 7 °C/perces emelkedésnél az új ág kb. 1,5 perccel a korábbi csökkentés előtt lépett. A 14:26-os, 220 °C-os csúcsnál a vízhő a 85 °C-os alapjel közelében volt, ezért a vízoldali határ ott semmilyen csökkentést nem engedett; az ilyen csúcsokat az alapjel módosítása nem tudja megelőzni. A 3 perces előretekintés, az 1 °C/perces küszöb és a 30 másodperces ablak próbaértékek, valós kazánüzemben még nincsenek igazolva.

### 2026-12-29 – Előretekintés begyújtáskor és a megfigyelési idő kihagyása

A december 28-i naplóban a 238,75 °C-os begyújtási csúcs alatt a füsthő már 12:23-tól a cél fölött volt, de a vízhő 12:28-ig 70 °C alatt maradt, ezért a vezérlő nem avatkozott be. Utána a 120 másodperces égésfigyelés még két percet várt. A 14:22-es újrarakásnál a füsthő 40 °C/perccel emelkedett, és a csökkentés itt is csak a figyelési idő után indult.

Változások:

- Ha a füsthő a cél fölött gyorsan emelkedik, az előretekintő csökkentés 70 °C-os vízhő alatt is léphet. Ez az ablak addig marad nyitva, amíg a kért alapjel a maximum alatt van és a füsthő a cél − 20 °C fölött, így a kérés nem ugrik vissza a teljes alapjelre. A vízoldali alsó határ ekkor is érvényes.
- Gyors emelkedésnél az előretekintés nem várja meg a 120 másodperces figyelést. Mintahiba után viszont a teljes figyelési időt ki kell várni.

A december 28-i napló visszajátszásában az első csökkentés 12:23:43-kor jönne a valós 12:31 helyett, a 14:23-as rakásnál pedig 14:23:43-kor a valós 14:25:26 helyett. Kockázat: hideg kazánnál az alacsonyabb alapjel gyengébb huzatot és lassabb felfűtést adhat.

### 2026-12-31 – Korábbi belépés megrakáskor, kiégési parázstartás

A december 30–31-i éjszakai napló (`history4.csv`) alapján:

- **Korábbi belépés gyors emelkedésnél.** Az előretekintés a cél alatt is léphet, legkorábban a cél − 40 °C-nál, ha a szűrt füsthő legalább 5 °C/perccel emelkedik, és a 3 perces előrebecslés a cél + 5 °C fölé esik. A belépési pont tehát az emelkedés sebességétől függ: a cél − 40 °C-hoz legalább kb. 15 °C/perc kell, 6 °C/percnél a belépés kb. a cél − 10 °C körül van. Az üzemi ablak a cél − 20 °C alatt is nyitva marad, amíg a gyors emelkedés tart és a kért érték a maximum alatt van. A visszajátszásban a 21:39-es megrakásnál (40–78 °C/perc) az első csökkentés 163 °C-nál, 21:40:12-kor jönne a valós 21:40:53 helyett, és 76 °C-ot 21:42:12-re érne el. A csúcsot ez sem szünteti meg: a valós naplóban a füsthő 11–19%-os ventilátor mellett is 15 percig 220 °C fölött maradt.
- **Kiégési parázstartás (`burnout-sustain`).** Megerősített együttes hűlés vagy leégés végi tartás után, ha a szűrt füsthő nem emelkedik és legfeljebb a HA-ban állítható **Kiégés füstgáz–víz különbség** (alap 25 °C) értékkel melegebb a víznél, a vezérlő a helyi vízhő egész része − 3 °C-ot kéri, legalább 65 °C-ot. A TECH a saját, a helyinél kb. 1,5–2 °C-kal alacsonyabb vízhőjével eléri ezt az értéket, és parázstartásba (Supraveghere) lép: a ventilátor áll, csak időnként fut rövid ideig. A kért érték a hűlő vízzel együtt csökken, így a TECH nem kerül 5 °C-kal az alapjel alá, ami visszakapcsolná normál üzembe. A visszajátszásban a parázstartás 1:30-kor indulna, a TECH saját tűz-vége jelzése (3:56) előtt kb. 2,5 órával.
- **Megrakás felismerése parázstartásból.** A leégési mélypont fölötti 20 °C-os emelkedés mellett most az is új tüzelésnek számít, ha a füsthő legalább 10 °C-kal a mélypont fölött van és legalább 5 °C/perccel emelkedik (`reload-release`). Ilyenkor a vezérlő visszaadja a teljes alapjelet; a TECH a víz és az alapjel közti legalább 5 °C-os különbség miatt visszavált normál üzembe. *(2027-01-01: a gyors, 10 °C-os szabály megszűnt, lásd lent.)*

A Buderus útmutató szerint a TECH teljes kiégést (Ardere completă) akkor jelez, ha a kazánvíz 45 percen belül 5 °C-ot hűl és közben nem melegszik vissza; a füsthőt ehhez nem használja. Ezért késik, ha a parázs még tartja a víz hőmérsékletét. A parázstartás ventilátorműködését az útmutató főmenü-táblázata szerint a **Menţinere putere** (parázstartási teljesítmény, 1–100%), a **Modul de siguranță** (futásidő, 5–120 s) és a **Întrerupere timp de lucru suflantă la Supraveghere** (szünet, 1–60 s) paraméter állítja. [Üzemmódok és paraméterek, 24–25. oldal](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=24)

Kockázatok: a 25 °C-os küszöb, a 3 °C-os ráhagyás és a gyors megrakás 10 °C-os, illetve 5 °C/perces küszöbe próbaérték. Ha a TECH a parázstartásban ajtónyitáskor nem indítja a ventilátort, a megrakás csak lassabban emeli a füsthőt, és a felismerés később jön.

### 2027-01-01 – Hamis új tüzelés és a leégés utáni ventilátorfelpörgés

A december 31-i éjszakai naplóban (új firmware) a leégés utáni tartás két hibát mutatott:

- **Hamis `reload-release` 1:29-kor.** A füsthő 105-ről egy mintán át 95 °C-ra esett, majd 90 másodperc alatt 117 °C-ra emelkedett, valószínűleg ajtónyitás vagy parázspiszkálás miatt. A lecsengés mélypontja alacsony viszonyítási alapot adott, ezért a visszatérés a gyors, 10 °C-os szabály szerint új tüzelésnek tűnt. A vezérlő 86 °C-ot kért, és mivel a füsthő a cél − 20 °C alatt maradt, a teljes alapjel 2,5 órán át, a TECH tűz-vége jelzéséig (4:01) 70%-os ventilátorral maradt.
- **Ventilátorfelpörgés tartás közben.** 0:38 és 1:29 között a kért 80 °C állandó maradt, miközben a víz 78-ról 73 °C-ra hűlt. A Sigma-különbség így 8 °C fölé nőtt, és a ventilátor 19%-ról 45–62%-ra pörgött fel a kihunyó parázs mellett.

Változások:

- **Lassú mélypont.** Az új tüzelés mélypontja a szűrt füsthő egy további, 60 másodperces időállandójú simításából számol, így egy rövid lecsengés nem húzza le. Új tüzelésnek csak a 20 °C-os emelkedés számít; a gyors, 10 °C-os szabály megszűnt, mert egyenletes emelkedésnél sem adott érdemi előnyt. Valódi megrakásnál ez kb. fél perccel későbbi felismerést jelent.
- **Az új tüzelés megerősítése.** Ha a `reload-release` után a szűrt füsthő nem éri el a cél − 20 °C-ot, a vezérlő visszatér a korábbi alacsony kéréshez (legfeljebb az aktuális alapértékhez) és a leégés utáni tartáshoz: 5 perc után, ha a füsthő már nem emelkedik legalább 1 °C/percet, legkésőbb 15 perc után. Így egy lassan begyulladó valódi megrakás (pl. 6 °C/perc) nem veszíti el a teljes huzatot. A maximális alapjel módosítása, illetve szenzorhiba törli a függő megerősítést.
- **Tartás közben a víz követése.** A leégés utáni tartásban az alapjel lépésenként (a beállított lépésközzel) követi lefelé a vízoldali alsó határt (`fade-end-lower`), így a Sigma a visszaszabályozási sávban marad. Csak akkor lép, ha a füsthő nem emelkedik 0,5 °C/percnél gyorsabban, és a cél − 20 °C alatt van, így egy kezdődő új tüzelést nem fojt vissza.
- **Parázstartás a lassú füsthővel.** A kiégési feltétel a szűrt és a lassú füsthő közül a nagyobbat veti össze a vízzel, így egy rövid lecsengés nem indít idő előtt parázstartást. A tartás kezdő mélypontja (a `cooling-lower` és a parázstartás belépésekor is) szintén a lassú füsthőből indul, nem egy pillanatnyi mélypontból.

A december 31-i napló visszajátszásában nincs hamis új tüzelés. Az alapjel 0:57-től lefelé követi a vizet, és a parázstartás (`burnout-sustain`) 1:52-kor indul, a TECH tűz-vége jelzése előtt kb. 2 órával. A visszajátszás a TECH egész fokos vízhőjéhez 1,5 °C-ot ad a saját hőmérő becsléséhez. Az 5/15 perces megerősítési idő és a 60 másodperces simítás próbaérték.

### 2026-12-29 – Puffer szivattyú termosztát

A `controller.yaml` a puffer relét a vízhő alapján kapcsolja. A HA-ban állítható a hideg küszöb (`Puffer Cold Temp`, alapérték 60 °C) és a meleg lekapcsolási küszöb (`Puffer Warm Off Temp`, alapérték 71 °C); a hiszterézis fix 3 °C.

- A hideg küszöb alatt a relé bekapcsol, és a „meleg” állapot törlődik.
- Felmelegedés közben a relé bekapcsolva marad; a lekapcsolási küszöb + 3 °C (alapérték 74 °C) elérésekor a vezérlő megjegyzi, hogy a víz felmelegedett.
- Meleg állapotban a lekapcsolási küszöb alatt a relé kikapcsol, és csak a küszöb + 3 °C-nál kapcsol vissza.
- Vízhőmérő-hibánál a relé bekapcsol.

A relé a DHW reléhez hasonlóan kapcsolódik: a `relay_puffer` bekapcsolása jelenti a „bekapcsolt” állapotot. A `Puffer Relay Status` és a `DHW Relay Status` a szivattyú engedélyezését mutatja (`on` = engedélyezve).

Kikapcsoláskor vagy érzékelőhibánál az automatikus írás leáll. A HA-ban a **Kazán automatikus DAC állapota** mutatja, hogy kézi kikapcsolás vagy szenzoradat miatti szünet történt. Szenzorhiba után a kód újraértékeli az égést, és érvényes mintákkal magától folytatja a parancsküldést, ha a kapcsoló BE állásban maradt. Az első új parancs lehet az üzemi alapjel. Kézi KI állásban a helyreálló szenzoradat sem engedélyezi a kimenetet.

A DAC szünet alatt az utolsó feszültségen maradhat. Bekapcsolt kazánbemenetnél ez nem adja vissza a TECH saját kézi alapjelét. Az indulási kimenet, az I²C-szakadás utáni állapot és a visszaállás külön vizsgálandó. Az első automatikus próbát a kazántól leválasztott DAC-kal végezd. Az üzemi használathoz ellenőrizni kell a visszaállás módját, és a gyári védelmeknek működőképeseknek kell maradniuk.

**Igazolt:** a bemenet elérhető; jel nélkül 65 °C-ra esik a kért hőmérséklet.

**Gyári dokumentáció:** a Buderus Logano román nyelvű szerelési útmutatója (6720830625, 2015/01) a 0 V-ot a minimális, a 10 V-ot a maximális kazánvíz-alapjelhez rendeli. Aktív analóg módban a célhőmérsékletet erről a bemenetről adja meg a rendszer. A 30 kW-os változathoz a műszaki táblázat 85 °C maximális kazánhőmérsékletet közöl. Az adott CS-882 1.1.11 vezérlő mért végpontjai, a köztes leképezés és a jelkimaradási viselkedés külön ellenőrzendő. [Buderus szerelési útmutató](https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf#page=27)

### Felhasználói mérések, 2026. december 5.

| Mért feszültség | TECH kijelzőjén beállított vízhőmérséklet |
|---:|---:|
| 1,31 V | 68 °C |
| 3,23 V | 72 °C |
| 4,55 V | 75 °C |

Az újabb, felhasználó által közölt 0–10 V-os mérési sor az irányadó: [DFR1071–TECH kalibráció](meresek/dfr1071-tech-kalibracio.csv). A feszültségek HA-ban kért értékek, nem a TECH-bemeneten külön műszerrel mért értékek. A 0 V-os kérésnél kijelzett 65 °C és a korábban nyitott bemenetnél látott 65 °C külön mérési állapot.

A korábbi beszélgetés a kapcsolási rajz alapján az 5-ös érintkezőt GND-ként, a 7-est analóg pozitív bemenetként azonosította. **A tényleges készülék csatlakozóját és a gyári rajzot bekötés előtt ismét ellenőrizni kell.** A bemeneti impedancia, az áramigény és a belső leválasztás nem ismert. Hideg, tüzelés nélküli vizsgálat szükséges; a bekötést áramtalanított készüléken, megfelelő szaktudással kell elvégezni. Független elem/jelforrás használata csak az elektromos feltételek ellenőrzése után, mért feszültséggel, 10 V túllépése nélkül jöhet szóba.

Kimérendő a tényleges minimum/maximum, linearitás, lépésköz, reakcióidő, zajérzékenység, bemeneti jel elvesztésének viselkedése és az analóg mód hatása a gyári üzemmódokra. A bemenet aktiválása megváltoztathatja a kézi célhőmérséklet-állítás működését.

## 9. Tervezett hardver

| Elem | Állapot / követelmény |
|---|---|
| Meglévő szabályozó ESP | A jelenlegi ESP8266 D1 mini, a meglévő szenzor- és relékiosztással |
| K termoelem + illesztő | Meglévő; integráció megtartása |
| DS18B20 | Meglévő; helyzet és mérési karakterisztika ellenőrzése |
| DFRobot GP8403 (DFR0971) | Elsődleges DAC-jelölt, 2 csatorna, 12 bit, I²C, 0–10 V mód, ESPHome támogatás |
| GP8101S (DFR1036) | Korábban vizsgált alternatíva, PWM bemenet, 8 bit |
| Galvanikus leválasztás | A korábbi dokumentáció-ellenőrzésben nem szerepelt explicit előírás; szükségessége elektromos vizsgálattal tisztázandó |
| Független watchdog + váltórelé | Tervezett, a szabályozó ESP hibája esetén az igazolt tartalékjel kiválasztására |
| Független 10 V referencia | Tervezett; tápellátási és egyéb hibák elemzendők |

A GP8403 önmagában nem galvanikusan leválasztott és nem hibabiztos. Az izoláció kérdését nem lehet kizárólag a másik ESP UART-kapcsolatából eldönteni: itt két fizikailag külön eszközről van szó. A TECH kisfeszültségű oldala, a referencia GND és a tápellátás biztonságát ellenőrizni kell.

Korábbi árbecslés: GP8403 kb. 47–68 lej; teljes kiegészítő elektronika kb. 117–188 lej, a leválasztás és tartalékáramkör függvényében. Ezek nem aktuálisan ellenőrzött ajánlatok és nem végleges BOM.

## 10. Hibabiztos visszaállás – kiemelt követelmény

A felhasználó által választott cél: az ESP meghibásodása esetén a TECH **10 V-os jelet** kapjon, hogy a külső optimalizálás megszűnjön. Ez csak akkor megfelelő, ha a 10 V ténylegesen az eredeti, engedélyezett üzemi alapjelnek felel meg. A maximális célhőmérsékletre állítás nem automatikusan biztonságos minden üzemállapotban.

Elvi megoldás: a váltórelé alaphelyzetben (NC) a független tartalékforrást választja, és csak ellenőrzött, aktív életjel mellett kapcsol a DAC-ra. A watchdog ne egyszerű statikus GPIO-szintet figyeljen; lefagyás esetén az magas maradhat. Az életjelnek a ténylegesen sikeres helyi mérési és szabályozási ciklushoz kell kötődnie, nem pusztán egy függetlenül futó PWM-hez.

Ellenőrizendő hibák: ESP-táp elvesztése, lefagyás, újraindulás, OTA, hibás szenzor, DAC- vagy I²C-hiba, beragadt DAC, hibás watchdog/relé, független referencia elvesztése és a jelvezeték szakadása. A jelvezeték szakadása a jelenlegi megfigyelés alapján alacsony célértéket eredményezhet; a relé nem oldja meg önmagában ezt a hibát. A fix 10 V forrásnak az ESP hibájától függetlenül kell rendelkezésre állnia.

A kazán eredeti túlmelegedésvédelmét, hőelvezetését, szivattyúvezérlését és gyári biztonsági funkcióit nem szabad megkerülni. A kiegészítő rendszer nem biztonsági vezérlő. Az aktív szabályozás üzembe helyezése előtt a gyári dokumentáció és szükség esetén kazánszerviz/szakember bevonásával validálni kell a működést.

## 11. Szoftverkövetelmények

- ESPHome a szabályozó eszközön; az eredeti Arduino UART-olvasó külön marad.
- Helyi hőmérsékletmérés, MQTT előfizetés, GP8403 illesztés, diagnosztika és kalibráció külön logikai részekben.
- Elsőként passzív/árnyéküzem: a tervezett analóg feszültség és célhőmérséklet számítása, naplózása; nincs kazánra küldött dinamikus beavatkozás.
- A [tech-boiler-shadow.yaml](kazan/tech-boiler-shadow.yaml) és a [boiler_shadow.h](kazan/boiler_shadow.h) a meglévő ESPHome konfiguráció mellett használható árnyéküzemi csomag. A két fájl a fő YAML melletti `kazan/` almappába kerül. A fő YAML `packages:` blokkjába vedd fel a `tech_boiler_shadow: !include kazan/tech-boiler-shadow.yaml` sort.
- A csomag az `egt_temperature` és a `water_temperature` nyers mérési eseményeit figyeli, és az ESPHome meglévő naplójába ír `boiler_shadow` néven. Új Home Assistant-entitás nincs. Az árnyéküzemi hőmérsékletek és időzítések szemléltető paraméterek. A feszültségkimenet, a valódi égési fázis és az eszközoldali próbák a mérési eredményektől függenek.
- Ellenőrzés: kilenc modellforgatókönyv és 216 paraméter-kombináció futott le. A kibővített webes kezelőszerveket Chrome-ban ellenőriztük. Az ESPHome 2025.11.0 D1 mini tesztkonfigurációja és a C++ forrásgenerálás átment. A teljes firmware-fordításnál az ESP8266 fordító letöltése időkeretbe ütközött. Hardveres futtatás még nincs.
- Kézi tesztüzem csak megfelelően ellenőrzött hideg kazánnál.
- A későbbi aktív optimalizálás engedélyezése külön, alapértelmezésben tiltott funkció legyen.
- A helyi és TECH-mérések elemzéséhez a meglévő Home Assistant-idősorokat használjuk. Az ESP MQTT-előfizetése akkor szükséges, ha valamelyik TECH-adatot helyben is felhasználja.
- Wi-Fi/MQTT kimaradása és az ESPHome hálózati újraindítási viselkedése ne okozzon ellenőrizetlen beavatkozást.
- Verziókövetés, dokumentált beállítások, tesztelhető algoritmus, a működő régi firmware mentése.

A GP8403 ESPHome-komponens használatát a tényleges ESPHome-verzió dokumentációja alapján ellenőrizni kell. Korábban natív támogatást találtunk: https://esphome.io/components/output/gp8403/ (a komponens aktuális konfigurációs sémája ellenőrizendő).

## 12. Fejlesztési terv és elfogadási pontok

| Fázis | Feladat | Elfogadási feltétel |
|---|---|---|
| 0 | Meglévő források és konfigurációk összegyűjtése | Arduino-kód, ESPHome YAML, MQTT topicok, eszközök és szenzorhelyek ismertek |
| 1 | Analóg bemenet statikus vizsgálata | Hideg kazánnál mért leképezés, reakcióidő, határok és jelkimaradási viselkedés dokumentálva |
| 2 | Helyi és MQTT-adatok integrációja | Helyi hőmérsékletek működnek; MQTT-adatok megjelennek; kapcsolatkimaradás nem állítja le a mérést |
| 3 | Kalibrációs diagnosztika | Eltérés és késés kiértékelhető; nem összehasonlítható minták jelölve; korrekció nem alkalmazódik ellenőrizetlenül |
| 4 | DAC és tartalékjel próbapadi tesztje | Kimenet ténylegesen kimérve; releváns hibamódok ellenőrizve, a kazán aktív vezérlése nélkül |
| 5 | Árnyéküzem és Sigma megfigyelése | Teljes égési ciklusokon naplózott számított értékek; üzemi határok és átmenetek felmérve |
| 6 | Gyári működés és biztonsági feltételek validálása | Begyújtás/újrarakás, parázstartás, jelhiba, túlmelegedés-védelem és visszaállás tisztázva |
| 7 | Korlátozott aktív próba | Csak az előző fázisok elfogadása után, felügyelettel és megfelelő égésellenőrzéssel |
| 8 | Finomhangolás | Dokumentált mérések alapján; nincs igazolatlan megtakarítási állítás |

## 13. Hivatkozások a korábbi beszélgetésből

Ezek kiinduló dokumentációs hivatkozások, nem a mostani átadási dokumentum készítésekor újra ellenőrzött források.

- Buderus Logano S171 szerelési útmutató (RO): https://www.centralinstal.ro/wp-content/uploads/2018/06/S171XX-IM.pdf — analóg bemenet, Sigma, műszaki adatok, kapcsolási rajz; korábban a 26–27., 40. és 44. oldalra hivatkoztunk, a konkrét PDF oldalszámozását ellenőrizni kell.
- Alternatív kézikönyv: https://www.tehno-sector.ro/lib/cataloage/fisiere/1666683675_buderus-logano-s171-tech-st880.pdf
- DFRobot GP8403 termékjelölt: https://www.digikey.ro/ro/products/detail/dfrobot/DFR0971/18069239
- TME GP8403: https://www.tme.eu/ro/details/df-dfr0971/convertoare/dfrobot/dfr0971/
- ESPHome GP8403: https://esphome.io/components/output/gp8403/

## 14. Utasítás a projektet folytató Work / Codex számára

### 2026-12-05 – Leégés felismerése árnyéküzemben

A felhasználó szerint a Sigma általában néhány másodperc, legfeljebb körülbelül 5–10 s alatt reagál. A modell 5 és 10 s ventilátorparancs-késéssel is tesztelhető. A következő normál alapjellépésig legalább 70 s telik el. Ebből a hőválaszra hagyott 60 s egyelőre szimulációs feltételezés.

A helyi füst- és vízhőből képzett `fading` jelölés előfeltétele 2 perc aktív égésre utaló hőmérséklet. Utána három egymást követő egyperces ablakban együtt kell csökkennie a füsthőnek és a füst–víz különbségnek. A jelölés csak 190 °C-ig és legfeljebb 120 °C különbségnél indul. A szűrt füsthő 4 °C-os visszaemelkedése, elavult minta vagy 8 °C alatti különbség törli. Ezek próbaértékek. A pusztán csökkenő trendre épülő első változat saját alapjelcsökkentéskor is jelzett. Az új feltételekkel a stabil forgatókönyvekben megszűnt ez a téves jelzés. Analóg jelszakadás is okozhat leégésre hasonlító lehűlést.

A jelölés gátolja a normál, egyfokos visszaemelést. Az ablak elhagyása, a vízoldali határ vagy hiba továbbra is visszaadja az alapjelet. A csomag csak naplóz. A mérce valós üzemben a víznek átadott hő és az elégetett fa tömegének aránya. Ehhez a képernyőkép önmagában kevés.

A reprodukálható modellpróba a projektből a `node tests/simulator.cjs` paranccsal fut. A `tests/shadow_replay.cpp` a firmware fejlécét használja, és közvetlenül a projekt gyökeréből számított `meresek/` mappából olvassa a képernyőképek kézzel közelített idősorait. A szintetikus tüzelési ciklus ettől független. Az időtengelyek, az eredeti képek és a további leolvasott számok a [mérési jegyzékben](meresek/README.md) szerepelnek.

A december 3-i egész napos HA-grafikon külön visszajátszásában a kék görbe a TECH saját vízhőmérséklete. Az érintetlen algoritmus a két hosszabb lehűlés mellett a reggeli felfutás megszakadására, a kora délutáni átmeneti visszaesésre és egy rövid esti ingadozásra is jelzett. A délutáni gyári ventilátorleállás időpontjában még aktív volt a jelölés. Minden jelváltásnál 85 °C volt a számított alapjel. A képről közelített pontok időzítési pontossága korlátozott. A jelölés önmagában nem igazolja a tüzelőanyag elfogyását.

A november 30-i esti grafikonon a TECH visszaveszi, majd szakaszosan járatja a ventilátort, miközben a kazánvíz kb. 85–88 °C-on marad, és esik a füsthő. 22 óra körül a ventilátor visszatér kb. 70%-ra, és a füsthő átmenetileg emelkedik. A felhasználó felhívta a figyelmet arra, hogy csökkenő pufferoldali hőelvétel esetén a gyári visszaszabályozás hasonló görbét eredményezhet. A képen a puffer hőmérséklete, a tényleges hőátadás, a TECH üzemállapota és az eseménykori alapjel nincs ábrázolva. A C++ visszajátszás a képről közelített pontokon kb. 20:28 és 21:50 között leégést jelölt, a két váltásnál 85 °C-os számított alapjellel. Ez az eset mutatja, hogy a hosszabb várakozás önmagában nem választja szét a gyári visszaszabályozást és a tüzelőanyag fogyását. Összevetéshez a meglévő TECH Driver State, Boiler Set Temperature, Buffer Pump és az esetleg elérhető alsó pufferhőmérséklet vagy kazán-visszatérő használható. A szivattyú állapota önmagában nem méri az átadott hőt.

A november 28–30 közötti HA-nézet másik grafikonján a felhasználó a két rövid 100%-os ventilátorcsúcsot rakodásként azonosította, kb. 15:40-kor és közvetlenül 19:00 előtt. A második rakodás után a füsthő kb. 130 °C-ról 250 °C-ra nőtt. A képről közelített füsthő és TECH-vízhő C++ visszajátszásánál a második rakodást megelőző hűlésben aktív volt a leégésjel, a füsthő újrafelfutása törölte, végül a jelölés a 20 óra körüli ventilátorleállás előtt kb. 27 perccel megjelent. A 100%-os értékeket ebben a tesztben az események jelölésére használjuk, a két helyi hőmérsékletre épülő algoritmus nem kapja meg őket. Az időzítés a képernyőképről becsült, a 0%-os parancs pontos üzemmódjához TECH-állapotadat kell.

A négy képernyőkép C++ visszajátszásán egy külön összehasonlító próba 0, 5, 10, 15, 18, 20 és 25 perc folyamatos leégésjel után adott volna megerősítést. Az egyik változat lenullázta a várakozást, amíg a vízhő elérte a tesztalapjel mínusz 4 °C-ot. Ez a vízoldali feltétel kizárta a november 30-i, gyári visszaszabályozással összefüggő jelzést. A 18 perces megerősítés kiszűrte a december 3-i három rövid visszaesést, a két rakodásos mintán viszont a végső ventilátorleállásig kb. 10 perc maradt. Ugyanezen a mintán az egyik korábbi átmeneti visszaesés és a második rakodás előtti hűlés 18 percen át is fennállt. A 4 °C és a várakozási idők összehasonlításhoz választott értékek. A próbát a meglévő detektor kimenetére futtattuk, aktuális TECH-alapjel vagy közvetlen pufferadat nélkül. A gyári visszaszabályozás felismerése, a visszavonható gyanú és az alapjel módosításának feltételei külön döntést igényelnek.

Az ESPHome árnyéküzemi csomag és a szimulátor új `burn_trend` jelölései az `observing`, a `near-setpoint`, a `suspected-fade` és a `both-cooling`. A beállított 85 °C-os alapjel és a 4 °C-os vízoldali ráhagyás mellett a leégés megítélése 81 °C-tól szünetel, és 80 °C-on folytatódhat új trenddel. A gyanút a korábbi füsttrend alapján jelöljük. Az együtt hűléshez ettől számítva legalább 5 perc, 2 °C vízhő- és 8 °C füsthőesés kell. A szűrt füsthő 4 °C-os visszaemelkedése a mélypontról mindkét jelölést törli. A küszöbök árnyéküzemi próbaértékek. Az együtt hűlés a helyi szenzorok megfigyelése, amely rakodás előtt is előfordulhat. Gyanú alatt elmarad a normál alapjelemelés. A vízoldali korlát és az alapjel biztonsági visszaadása elsőbbséget kap.

A végleges C++ visszajátszáson a november 30-i célérték közeli szakaszhoz nem társult leégésgyanú. December 3-án a három rövidebb visszaesés csak gyanú maradt. A két rakodásos grafikonon a végső együtt hűlés kb. 23 perc előnyt adott a ventilátorleálláshoz képest. Mind az 1944 szimulációs próba átment. Ezek képről közelített időzítések és szintetikus modellpróbák. A frissítés nem kapcsolja be az analóg kimenetet.

A CSV-adatok alapján a detektor bővült a `flue-falling` állapottal. A puszta füsthőesés ekkor csak megfigyelés. Az alapjel normál visszaemelésének felfüggesztéséhez a jelzéskori vízhőhöz képest legalább 1 °C vízhőesés kell. Ha a víz visszamelegszik, és az esés 0,5 °C-ra vagy kisebbre olvad, a detektor visszavált a füsthőesés jelzésére. Az 5 perc, a 2 °C vízhőesés és a 8 °C füsthőesés a füsthőesés jelzésétől számít, így az együtt hűlés felismerése nem késik külön öt percet. Az 1 és 0,5 °C árnyéküzemi próbaérték.

A december 3-i három rövid visszaesés az új kódon végig füsthőesés maradt. A november 30-i célérték közeli esetben továbbra is szünetelt a megítélés. A két rakodásos visszajátszás végén a leégésgyanú kb. 25 perccel, az együtt hűlés kb. 23 perccel a ventilátorleállás előtt jelent meg. Külön C++ próba ellenőrzi, hogy stabil vízhő mellett a normál alapjel-visszaemelés megtörténhet, míg a vízhőeséssel alátámasztott gyanúnál elmarad.

Az árnyéküzemi csomag Home Assistantban megjelenő **Füstgáz célérték** ESPHome-beállítása 170–230 °C között, 1 °C-os lépésekben állítható. Mentett érték nélkül 195 °C-ról indul. A D1 mini felhasználói értékváltoztatáskor az ESP8266 flashbe írja a beállítást. Induláskor az ESP ebből olvas, a Home Assistant visszakapcsolódáskor az ESP által közzétett értéket kapja. A célérték változásakor a füsthő célértéktől függő várakozási időzítők újraindulnak. A célérték és a javasolt kazánalapjel szerepel a naplóban. Az ESPHome 2025.11.0 kódgenerálása ellenőrizve. Tényleges eszközön újraindítással és tápmegszakítással külön ellenőrizendő.

A **Vízoldali tartalék** ugyanilyen, ESP-flashbe mentett Home Assistant-beállítás. Az árnyéküzemben és a szimulátorban 1,0–8,0 °C között, 0,1 °C-os lépésekben állítható. A kezdeti érték 4,0 °C. A szabályozó a teljes tizedes értéket hozzáadja a helyi vízmintához, és az így kapott alsó határt egész °C-ra felfelé kerekíti. A tartalék a célérték közeli megfigyelési határt is eltolja. A következő vezérlési ciklus ellenőrzi a megemelt határt. Az 1,0 és 1,3 °C-os modellpróbákban nem jelentkezett korai parázstartás működő analóg jel mellett. A gyors felmelegedési forgatókönyv 16 futásában a hőimpulzus utáni lehűlés gyanút váltott ki, együtt hűlést nem. Az új minimum csak az árnyéküzemi beállítási tartományra vonatkozik.

A Fokozatos leégés alapbeállítású szimulációjában 11:00-kor a füsthőesés jelzésekor 80 °C a kért alapjel és kb. 51% a ventilátorparancs. 11:34-kor a szokásos visszaemelés 81 °C-ot kér, majd a 175 °C alá eső szűrt füsthőnél 12:32-kor a szabályozás visszaadja a 85 °C-os alapjelet. Mire 13:20-kor megjelenik a leégésgyanú, a ventilátorparancs már 70%. Külön modellpróbában a 11:00-tól 16:56-ig tartó időszak átlagos ventilátorparancsa a jelenlegi 65%-ról 56%-ra csökkent az addigi alapjel megtartásával, és 52%-ra a vízoldali határig, már gyanúval alátámasztott hűlés közbeni lépésenkénti csökkentéssel. A füsthő lehűlése ebben a modellben előírt görbe, így a próba a parancs eltérését mutatja. A mért légszállítás, égésminőség és hőnyereség külön vizsgálandó. Az alternatívák a vezérlő jelenlegi kódjába nincsenek beépítve.

A szimulátor **Leégési próba a modellben** mezője az eredeti szabály mellé felveszi az alapjel tartását és a vízhőhöz igazított csökkentést. Csak már megtörtént alapjelcsökkentés után lépnek működésbe. A füsthőesés önmagában tartást indít, a követő változat vízhővel alátámasztott gyanúnál léphet lejjebb, a vízoldali határig. A párhuzamos szaggatott ventilátorgörbe az eredeti szabályt mutatja. A két alternatíva a szimulátor része, ahol a Fokozatos leégés 16:00 pontján 70%, 60% és 49% hasonlítható össze alapbeállításokkal.

A már futó leégési próbát a 70 °C alá eső vízminta önmagában nem fejezi be. A Fokozatos leégés alapbeállításainál 20:40-kor a tartó mód 80 °C-on, a követő mód 77 °C-on marad. A 70 °C-os feltétel az új alapjelcsökkentés indítását továbbra is korlátozza.

A december 4–5-i HA-előnézet közelítő adatai a `meresek/december-04-05-elonezet.csv` fájlba kerültek. A tényleges C++ árnyékvezérlő visszajátszásánál mindkét lehűlés és a köztes felfutás megjelent a detektorban. A ritka pontok interpolációja 21:25 előtti visszamelegedést is feltételez, ezért a visszaállás pontos időpontja nem következtethető ki. A számított alapjel a mintában végig 85 °C volt. A jelenlegi C++ árnyékvezérlő továbbra is visszaadja az alapjelet 70 °C alatti víznél vagy a füsthő célsávja alatt 20 °C-kal. Az ettől eltérő leégési tartás kizárólag a szimulátor külön választható próbája. Az aktív megoldáshoz a mért analóg végpontok, a hibaállapot és az átváltás tisztázása szükséges.

A normál vízoldali határ elérése vagy az üzemi ablak elhagyása után a szimulátor és a C++ árnyékvezérlő visszaadja az alapjelet, majd a feltételek visszatérésekor újra megfigyeli az égést és ismét korlátozhat. Az érzékelő hibája korábbi korlátozás után külön zárolást tart fenn. A szimulátor az analóg vezeték szakadását szintén zárolja. Az ESPHome C++ árnyékkód analóg vezeték-felügyeletet nem tartalmaz. Az újraengedés 120 másodperces megfigyelése és az ezt követő normál lépésvárakozás szintetikus C++ tesztben ellenőrzött.

Az árnyékvezérlőbe bekerült a szimulátor vízhőt követő leégési próbája. Korábban minősített és lecsökkentett alapjel esetén füsthőeséskor megtartja a kérést, a vízhővel alátámasztott gyanúnál a vízoldali határig csökkentheti. A már futó leégési tartást a 70 °C alatti vízhő önmagában nem szünteti meg. Szenzorhiba, vízoldali korlát és a trend megszűnése továbbra is visszaadást eredményezhet. A december 3-i visszajátszásban 10:08-kor 83 °C-os tartás, 10:23-kor 82 °C-os leégési lépés szerepel. A december 4–5-i ritka előnézeten nem alakult ki előzetes korlátozás, ezért ott az alapjel továbbra is 85 °C maradt. C++ szintetikus próbán a 70 °C alatti tartás és a füsthő újrafutására adott visszaállás átment. Minden eredmény árnyékszámítás.

Az árnyékvezérlő és a szimulátor korábban akkor is törölte a már észlelt leégési állapotot, amikor a füst és a víz különbsége 8 °C alá zárult. Ekkor a modell visszaadhatta a teljes alapjelet. A változtatás az aktív leégésjelölést megőrzi a különbség összezárásakor. Az újrafelfutás, az érvénytelen minta és a vízoldali korlát továbbra is érvényes. Szintetikus C++ regressziós próba ellenőrzi a 8 °C alatti tartományt, az összes korábbi C++ visszajátszás átment. Ez az állapot a füsthő 4 °C-os visszaemelkedéséig vagy más visszaállítási feltételig fennmaradhat. A gyári leégésjel és az ajtóállapot nem helyi bemenet.

A december 4–5-i visszajátszásból kiderült, hogy amikor a füsthő a célsáv feletti állapot nélkül kezd lehűlni, a korábbi árnyékvezérlő nem csökkentett alapjelet. A módosított követő próbában a legalább 120 másodpercen át minősített üzemi időszakban észlelt füsthőesés megőrzi a leégési belépés jogosultságát. Ha utána a vízhő is a leégésgyanú feltételének megfelelően esik, a javasolt alapjel a teljes alapértékről is csökkenthető. Az első lépéskor még legalább 70 °C helyi vízhő kell, majd a már elindult leégési tartás ez alatt is folytatható. A becsült december 4–5-i visszajátszás mindkét lehűlésénél 85-ről 84 °C-ra indult a csökkentés. A ritka interpolált pontok miatt ez nem bizonyít tényleges üzemet vagy pontos időzítést. Az ESPHome-csomag változatlanul csak árnyékértéket naplóz.

A felhasználó kérésére a Fokozatos leégés szimulációja is változott. A korábbi modell a füsthő-lehűlést kizárólag előírt görbéből számolta, így az égéscsökkenési szakasz füstgörbéje nem reagált a ventilátor változására. Az új képlet szemléltető ventilátorhatást is tartalmaz. Ennek 0,45 °C/százalék együtthatója feltételezés, kazánon nem kalibrált. A korábban dokumentált pontos szimulátoros összehasonlító értékek emiatt az előző modellváltozatra érvényesek.

A leégés előzetes füsthőküszöbe a beállított füstgáz-cél mínusz 5 °C és a 190 °C közül a kisebb. A 190 °C-os felső plafon megtartott kísérleti korlát, nem gyári érték. Az eltérő célértékekre lefuttatott próba ellenőrzi a detektor időzítését. Az ESPHome árnyékkód és a szimulátor azonos küszöböt használ.

Az árnyékvezérlő leégés közbeni érzékelőhibáját négy C++ eset ellenőrzi. A víz- és füstgázérzékelő külön-külön küldhet érvénytelen mintát vagy hagyhatja abba a mintaküldést. Az érvénytelen mintát a következő kiértékelés, a mintakiesést a 30 másodperces víz-, illetve a 20 másodperces füstgáz-frissességi határ lejárta jelzi. Visszatérés után a teszt megköveteli az új megfigyelési ablakot, majd az automatikus csökkentés folytatását.

A felhasználó leégés alatt csökkenő ventilátort szeretne. A Fokozatos leégés modell alapbeállítású követő próbájában ez nem teljesül végig. 16:00-kor a kért 77 °C-os alapjel a 85 °C-os alapból engedett 8 °C-os maximális csökkentés alsó határa. Ahogy a víz tovább hűl, a Sigma-modell egyre nagyobb különbséget lát és a ventilátort kb. 51%-ról 25:00-ra 69%-ra emeli. A tényleges CS-882 Sigma-reakciót és a 77 °C alatti analóg leképezést, illetve a 8 °C-os korlát helyességét a modell nem igazolja. A szimulátor állapotsora jelzi az alsó határt és az ebből következő ventilátornövekedés lehetőségét.

A szimulátorban a maximális alapjelcsökkentés összehasonlítás céljából 8–15 °C között állítható. A modell minimum alapjele 70 °C. Alapbeállítású Fokozatos leégés és vízhőt követő mód esetén a 25. percben 8 °C maximális csökkentésnél 77 °C alapjel és 69% ventilátor, 12 °C-nál 73 °C és 55%, 15 °C-nál 72 °C és 51% adódott. A motorparancs és a füsthő modellfeltételezés, nem mért üzem. A slider nem módosítja az ESPHome-csomag beállítását. A 77 °C alatti céltartomány analóg leképezése és a folytonos ventilátorüzem határa további kimérést igényel.

Felhasználói kérésre a szimulátorban a maximális csökkentés tartománya 8–20 °C, az alapérték 20 °C. Az ESPHome árnyékvezérlőben a maximális csökkentés 20 °C, az alsó alapjelhatár 65 °C. A szabályozás indulásához szükséges 70 °C-os vízhőfeltétel ettől külön érték. Az 1,5 °C-os vagy a Home Assistantban elmentett víztartalék továbbra is meghatározza a pillanatnyi alsó alapjelhatárt. A tényleges analóg leképezés, a 65 °C-os cél és a gyári ventilátorválasz nincs ellenőrizve. A változtatás az árnyéküzemi számításban van.

A felhasználó által kiválasztott szimulátoros beállításokat az ESPHome árnyékcsomagba is átvezettük. A füstgáz-cél 195 °C, a vízoldali tartalék új telepítéskor 1,5 °C, a maximális alapjelcsökkentés 15 °C, a tartós füsthőeltérés várakozása 40 másodperc. A korábban HA-ban elmentett víztartalékot a visszaállítás megőrzi. Az alapjellépések közti hőválasz-várakozás továbbra is 70 másodperc. Az újrarakás forgatókönyv és a 70%-os ventilátormodell a szimulátorba tartozik, az ESP nem kap ajtójelet és a gyári ventilátorszázalékot nem állítja. A kiválasztott értékek árnyéküzemben vizsgálhatók.

Felhasználói pontosítás a saját TECH vezérlőről: parázstartás akkor lép be, amikor a TECH által mért kazánvíz eléri a kért kazánvíz-hőmérsékletet. Ha a kért érték legalább 1 °C-kal nagyobb, ez az átmenet nem történik meg. Az észlelés a TECH saját mérésére és kért értékére vonatkozik. A helyi DS18B20 és a TECH mérése közti eltérés, az időzítés, valamint az analóg jel kért értékké alakítása továbbra is befolyásolja a helyi számítás biztonsági ráhagyását. A beállítható 1 °C teljes vízoldali tartalék a helyi mintára vonatkozik, az azonos értéket feltételező szintetikus C++ próbában 70 °C minta mellett 71 °C célértéket engedett, majd 71 °C-os új minta érkezésekor 72 °C-ra növelte az alsó határt és visszaadta a teljes alapjelet.

Ezt a fájlt tekintsd a projekt követelményspecifikációjának és döntési naplójának. Ne kezdd újra a korábban elvetett vezérlőcsere vagy dokumentálatlan UART-írás vizsgálatát. Tartsd meg a két ESP-s architektúrát, a helyi szenzorokra épülő számítást, az opcionális MQTT-adatokat és a kalibrációs összehasonlítást.

Elsőként vizsgáld meg a rendelkezésre bocsátott meglévő Arduino- és ESPHome-forrásokat, az MQTT topicokat, valamint a szenzorok konfigurációját. A tényleges adatstruktúrák és mérési eredmények alapján frissítsd ezt a specifikációt. Ne találj ki hiányzó GPIO-kat, topicokat, üzemi határértékeket vagy kalibrációs paramétereket. Az első szoftveres cél a helyi mérés, MQTT-integráció és kalibrációs diagnosztika, majd az árnyéküzem; ne aktiváld automatikusan a kazán vezérlését.

A projekt fő mérföldkövei és új, felhasználó által igazolt mérései kerüljenek vissza ebbe a Markdown fájlba, hogy a további munkamenetekben megmaradjon a folytonosság.

### 2026-12-24 – A két leégésgyanú visszajátszása

A [CSV-s üzemhelyzet](kazan-szimulator.html#december-24) a [december 23–24-i HA-export](meresek/README.md) állapotait játssza vissza, nem a modell előrejelzését. December 24-én 01:23:05-kor (UTC+2) az első `suspected-fade` jelzéssel megindult a csökkentés. Öt `cooling-lower` döntés után 01:29:04-kor a gyanú megszűnt, `both-cooling` nélkül. A TECH-alapjel 85-ről 80 °C-ra csökkent, majd 85 °C-ra tért vissza. A 01:45:05-kor kezdődő második gyanú 01:49:25-kor `both-cooling` állapotba váltott. Az exportban nincs helyi DS18B20 és szűrt füsthő, így az első jelzés téves volta nem igazolható. A vezérlési feltételek nem változtak.

### 2026-12-24 – A gyanú és a csökkentés szétválasztása a szimulátorban

A választható próba a `suspected-fade` alatt tartja az addigi alapjelet. Leégés miatti csökkentést csak `both-cooling` esetén enged, a vízoldali korlát és a lépésközi várakozás megtartásával. A naplózott trendet rögzítve az első gyanúnál öt, a másodiknál négy lépés maradna ki. Mindkét esetben 85 °C lenne a tartott érték. A másodiknál a trend 4 perc 20 másodperccel később engedné a csökkentést. Ez a napló döntéseinek összevetése, nem a módosított kazánüzem előrejelzése.

A Fokozatos leégés modellben (195 °C cél, 1,5 °C tartalék, 20 °C maximális csökkentés, 40 s várakozás, 70% üzemi maximum) az első leégési lépés 12:20 helyett 15:00-kor történt. A 16. percben az új próba 79 °C-ot és 58%-ot, a korábbi követés 76 °C-ot és 48%-ot adott. A korai csökkentések elkerülésével tehát tartós hűléskor is késik a visszaszabályozás. Az ESPHome és a DAC működése nem változott. A próba kikapcsolható. A változtatás előtti négy fájl a projekt gyökerében lévő `szimulator-2026-12-24-szetvalasztas-elott.zip` mentésben található.

### 2026-12-24 – A megerősítés feltétele a vezérlőben

A [vezérlő forrásában](kazan/boiler_shadow.h) a `suspected-fade` továbbra is megjelenik a naplóban, de a vezérlő megtartja az addigi kérést (`cooling-hold`), akkor is, ha az még 85 °C. Leégés miatt csak `both-cooling` állapotban léphet 1 °C-kal lejjebb (`cooling-lower`). A vízoldali alsó határ, a védelmi emelés, a lépések közötti legalább 70 másodperc és a trendfelismerés feltételei nem változtak.

A szimulátor jelölőnégyzete csak az összehasonlítást vezérli. Az ESP-re nem történt feltöltés. A módosítás előtti forrás, C++ visszajátszás és ez a napló a `vezerlo-2026-12-24-szetvalasztas-elott.zip` fájlban található. Csak a vezérlő visszaállításához a mentésből a `kazan/boiler_shadow.h` fájlt kell visszamásolni.

### 2026-12-24 – Újabb leégéskövetés 150 °C alatti füsthőnél

A [délutáni naplóban](meresek/README.md) 16:56:17-kor a trend `both-cooling` állapotból `observing` állapotba váltott, 16:56:27-kor a TECH ismét 85 °C-ot jelzett. A 4 °C-os szűrt füsthő-visszaemelkedés továbbra is megszakítja a követést, mert újrarakás is történhetett. Ha közvetlenül előtte már `both-cooling` volt, az új kód nem követel ismét 150 °C-os füsthőt a detektor indításához. A régi időablakokat és referenciaértékeket nem viszi tovább. Hidegindítás, szenzorhiba, célérték közeli vízhő vagy puszta gyanúból történő visszamelegedés után nincs ilyen kivétel.

Az új füsthőeséshez ismét három egymást követő egyperces esés kell a füsthőben és a füst–víz különbségben. A csökkentéshez az új füsthőesés kezdetétől legalább 5 perc, 2 °C vízhőesés és 8 °C szűrt füsthőesés szükséges. Az [összehasonlításban](kazan-szimulator.html#ujraeszleles) 17:01:18-kor új füsthőesés, 17:17:47-kor gyanú, 17:20:07-kor az első 85-ről 84 °C-ra lépés adódott. 17:40-kor a korábbi kód 85 °C-ot, az új 70 °C-ot kért. Ezek rögzített bemenetekkel, a TECH vízhőjével számított értékek, nem a módosított kazánüzem mérései.

Mentés: `vezerlo-szimulator-2026-12-24-ujraeszleles-elott.zip`. A vezérlő visszaállításához a mentett `kazan/boiler_shadow.h` szükséges. A módosítás nem került fel az ESP-re.
