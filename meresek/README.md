# Kazánmérések és grafikonok

## December 24. délután – Újraészlelés 150 °C alatt

Az [összehasonlító forgatókönyv](../kazan-szimulator.html#ujraeszleles) a [history (2).csv](../history%20%282%29.csv) adataival mutatja a két vezérlőváltozat **számított kérését**. A korábbi kódot a szaggatott barna, az újat a folytonos lila vonal jelöli. Az eseménygombok az új kód trendváltásaihoz ugranak. A naplózott TECH-alapjel külön olvasható, a ventilátorjel kizárólag mérési adat.

A modell 16:00:07-től fut, hogy az előző együttes hűlést is a bemenetekből ismerje fel. A látható időszak 16:50–17:40 (UTC+2). A HA-változásokat a legközelebbi másodpercre kerekíti, a füsthőt 10, a TECH vízhőmérsékletét 20 másodpercenként mintázza. Mindkét változat csak megerősített hűléskor csökkent, 1,5 °C vízoldali tartalékkal, legfeljebb 20 °C-kal, legalább 40 másodpercenként egy fokot. A helyi DS18B20 mérése nem áll rendelkezésre. A hőmérsékletek a két kódhoz azonosak, nem reagálnak a számított alapjelre.

A leégés végi tartás óta a 16:56:17-es trendváltáskor egyik változat sem ad vissza 85 °C-ot: mindkettő megtartja az addig elért 75 °C-os kérést a látható időszak végéig, ezért a két görbe itt egybeesik. A kb. 7 °C-os visszapattanás nem éri el az új tüzelés 20 °C-os küszöbét. A korábbi, 85 °C-os visszaugrás és az azt követő újraészlelés a naplózott TECH-alapjelen továbbra is látható.

Az offline adatfájl (`meresek/december-24-delutan.js`) újragenerálása a projekt gyökeréből: `node meresek/ha-naplo.cjs --delutan`.

## December 23–24. – Home Assistant-visszajátszás

A [szimulátor CSV-s üzemhelyzete](../kazan-szimulator.html#december-24) a [history (1).csv](../history%20%281%29.csv) állapotváltozásait mutatja UTC+2 szerint. Az **Időszak** mezővel a két leégésgyanú (01:10–02:00) és a teljes éjszaka (21:06–06:32) között lehet váltani. Az időpontgombok a naplózott trendváltásokhoz ugranak.

A `last_changed` az állapotváltozás ideje, nem feltétlenül a mérésé. A kijelzés a következő változásig tartja az utolsó állapotot, az `unavailable` időszakokat nem interpolálja. A kazánvíz a TECH mérése, nem a helyi DS18B20. A visszajátszás nem számolja újra a döntéseket. A `file://` megnyitáshoz a HTML mellett a `meresek/december-23-24.js` adatfájl is szükséges. Újragenerálása a projekt gyökeréből: `node meresek/ha-naplo.cjs`.

**Próba: csökkentés csak együttes hűléskor.** A CSV-nézetben a narancssárga szaggatott vonal a gyanú alatt megtartott alapjelet, a pontok a kimaradó `cooling-lower` döntéseket jelzik. A vonal a gyanú törlésekor vagy az együttes hűlés kezdetén véget ér. A többi görbe és a számszerű kijelzések továbbra is a naplót mutatják.

A modellben válaszd a **Fokozatos leégés** üzemhelyzetet és az **Alapjel követi a vízhőt** módot. A próbát bekapcsolva a folytonos görbék az új változatot, a szaggatott összehasonlító vonalak a korábbi követés alapjelét és ventilátorparancsát mutatják. A jelölés törlésével ugyanazon az időponton visszatérhetsz a korábbi működéshez.

## Korábbi mérések

A CSV-k az eredeti képeken látható értékeket és a visszajátszásokhoz korábban kézzel leolvasott pontokat őrzik. A grafikonpontok és az eseményidők közelítések. A kalibrációs táblázat a kézzel felírt mérési értékeket tartalmazza. A tizedesjel pont, az üres mezőhöz nincs rögzített érték.

| Fájl | Forrás és időtengely | Hőmérséklet |
|---|---|---|
| [Két esti égés](ket-esti-eges-1000050966.csv) | [1000050966.jpg](../.codex-attachments/c4f995fc-8b1f-4b7c-a870-9369ee9f9d87/64bdc909-b735-4fd3-a812-15eedb56f082/1000050966.jpg). A korábbi visszajátszás relatív percei. A képen a pontos naptári nap és a relatív kezdőperchez tartozó idő nem szerepel. | Helyi kazánvíz és füstgáz |
| [December 3.](december-03-1000050967.csv) | [1000050967.jpg](../.codex-attachments/ed6b66c1-944b-4691-924f-2251bed0b7d3/ad6adbfd-01e0-4971-ac2f-46313a970185/1000050967.jpg). Percek éjféltől. | TECH kazánvíz és helyi füstgáz |
| [November 30., célérték közeli visszaszabályozás](november-30-puffer-1000050968.csv) | [1000050968.jpg](../.codex-attachments/a067fcd8-bf33-4185-8b7c-3aa9a1f36e71/25bd5db6-8f9b-44ef-82e4-e6f64e3f1562/1000050968.jpg). Percek kb. 19:00-tól, éjfélen át. A puffer hőelvételéről a felhasználó adott kontextust. | TECH kazánvíz és helyi füstgáz |
| [Két ismert rakodás](ket-rakodas-1000050969.csv) | [1000050969.jpg](../.codex-attachments/2c4b9acc-5a69-4e16-8c1f-5b2763ebcf03/2f55caeb-ac41-4096-99f0-c756aa485edc/1000050969.jpg). Percek kb. 15:20-tól. Az adott naptári nap nem olvasható ki a november 28–30-i nézetből. | TECH kazánvíz és helyi füstgáz |
| [Hőmérők összevetése](homero-osszevetes-1000050929.csv) | `1000050929.jpg`, a beszélgetés korábbi csatolmánya. December 3–4. közötti nézet, a táblázat a hajnali nagyítás óra-perc értékeit őrzi. | TECH kazánvíz, helyi DS18B20 és helyi MAX31855 |
| [0–10 V mérési pontok](analog-alapjel-1000050965.csv) | [1000050965.jpg](../.codex-attachments/4ed8781a-c068-43f3-a908-49092a6bd62b/b26ab08c-6c0d-4dc8-b227-e793dba2aabd/1000050965.jpg). A papíron rögzített értékpárok. | Bemeneti feszültség és kijelzett TECH-alapjel |
| [Grafikonesemények](grafikon-esemenyek.csv) | Óra-perc szerint becsült jelváltások és a felhasználó által azonosított rakodások. | A ventilátor százaléka a TECH által jelentett érték. |
| [Grafikonjelmagyarázat](grafikon-jelmagyarazat.csv) | A képek jelmagyarázatában számmal kiírt értékek. | Külön vízhőmérők, füstgáz és ventilátor. |
| [December 22., aktív DAC-szabályozás](december-22-aktiv-dac-1000051499.md) | `1000051499.jpg`, a látható esti szakasz kézi leolvasása. | TECH vízhő és alapjel, helyi füstgáz, TECH ventilátorjel. |

A jelmagyarázat számaihoz nincs egyértelműen azonosítható mintavételi időpont a látható görbén. Ezeket a fájl külön tárolja.

Az újabb grafikon külön fájlt kap. A forráskép neve, a vízhőmérő típusa, az időtengely kezdőpontja és a felhasználó által megadott események itt kapnak bejegyzést. A visszajátszásra alkalmas fájlok fejléce `elapsed_min,flue_gas_c,water_c`. A C++ próba ezek között lineárisan interpolál. A hőmérők összevetése és a ventilátoresemények külön adatként szolgálnak.

A [december 4–5-i előnézet](december-04-05-elonezet.csv) kezdete megközelítőleg 17:35. Kizárólag ritka, képernyőről becsült pontokat és a két pont közötti egyenes interpolációt tartalmaz. A vízhő egyes köztes pontjai vizuális becslések. Az újrafelfutás pontos pillanata, az ajtóállapot és a tényleges TECH üzemállapot külön nem igazolt. A [megfigyelési jegyzet](ha-2026-12-04-05-megfigyeles.md) tartalmazza a körülményeket.

A `tests/shadow_replay.cpp` C++17-tel fordítható. A futtatható tesztet a projekt gyökeréből kell indítani, innen olvassa a `meresek/` útvonalakat.
