# Ouman EH-203 – ESP8266:n kenttätestausohje

**Testiversio 2.12.2026.** ESP32 + EH-203 2.15 on testattu ESPHome 2026.11.2:lla. ESP8266 ja vanhemmat Ouman-firmwaret eivät vielä ole tämän komponentin osalta hyväksymistestattuja. Tämä ohje on tarkoitettu yhteensopivuuden kokeilemiseen, ei valmiin asennuksen sertifiointiin. Komponentti tekee ainoastaan lukukyselyjä: ei Modbusia, kirjoituksia, etäohjausta tai pilvipalvelua.

## 1. Tarvikkeet ja lähtötilanne

- ESP8266-kehityskortti, esim. NodeMCU (esimerkissä `nodemcuv2`). D1 mini -kortilla valitse oikea `board: d1_mini`; tarkista todellinen pinout.
- 3,3 V:n TTL/RS-232-tasomuunnin, esimerkiksi testattu HW-027/MAX3232CSE-tyyppinen moduuli; varmista oman moduulisi käyttöjännite ja pinout.
- ESPHome Device Builder (suositus 2026.11.2 vertailukelpoisuuden vuoksi), Wi-Fi, Home Assistant.
- Kirjaa Oumanin firmwareversio LCD:ltä (esim. 1.43 tai 1.46) ja ESP8266-kortin malli ennen testiä.

Jos ESP8266:lla on jo toimiva oma Ouman-ohjelmisto, tallenna alkuperäinen YAML ja säilytä sen Wi-Fi-, API-, OTA-, laitenimi-, kortti- ja toimiviksi todetut UART-pinniasetukset. Älä käytä vanhaa lukijaa ja uutta komponenttia samanaikaisesti; poista vanhat UART-kyselyautomaatioiden tai lambda-koodin lähetykset testikonfiguraatiosta. Säilytä mahdollisuus palauttaa alkuperäinen ESP-firmware. Käytössä olevan EH-203:n asetuksia ei tarvitse muuttaa eikä laitetta tarvitse nollata.

## 2. Kytkentä

Alla oleva GPIO4/5-ohjelmisto-UART on kokeellinen. ESP8266:n UART0 jää USB-ohjelmointiin ja lokiin. Jos käytössä on ennestään todennetusti toimiva muu UART-ratkaisu, käytä sitä yhteensopivuuden varmistamiseksi.

| ESP8266 (NodeMCU) | MAX3232:n TTL-puoli |
|---|---|
| GPIO4 / D2 (TX) | Lähettimen TTL-sisääntulo (T1IN) |
| GPIO5 / D1 (RX) | Vastaanottimen TTL-ulostulo (R1OUT) |
| 3V3 | VCC (3,3 V moduulin tapauksessa) |
| GND | GND |

| EH-203:n sarjaliitäntä | MAX3232:n RS-232-puoli |
|---|---|
| A (Ouman lähettää) | Vastaanottimen RS-232-sisääntulo (R1IN) |
| B | Signaalimaa (GND) |
| C (Ouman vastaanottaa) | Lähettimen RS-232-ulostulo (T1OUT) |
| D | Ei kytkentää |

Liitäntänimet T1/R1 ovat esimerkkejä MAX3232:n kanavista. Varmista todelliset suunnat oman moduulin merkinnöistä ja mittauksilla. Älä yhdistä ESP:n GPIO:ta suoraan RS-232:een. Älä kytke RS-232-puolen mahdollista VCC-napaa. MAX3232 ei erota maita galvaanisesti.

**Turvallisuus:** tee kytkennät jännitteettöminä. Älä avaa tai käsittele verkkosähköosia. Ohjelmoi ESP8266 ensin Oumanista irrotettuna. Varmista UART:n lepotila (TTL TX korkea, RS-232 TX negatiivinen) ja tee tarvittaessa erillinen silmukkatesti ennen kytkentää. Tarkista myös käynnistys/reset; staattinen yleismittarilukema ei yksin osoita käynnistyksen häiriöttömyyttä. Jos Oumanin näyttö pimenee, hälyttää odottamattomasti tai toiminta muuttuu, irrota uusi liitäntä turvallisesti ja keskeytä. Pysyvässä asennuksessa harkitse tarkoitukseen sopivaa galvaanisesti erotettua RS-232-ratkaisua. Kytkentä ei ole turvallisuushyväksyntä. Katso [wiring.md](wiring.md).

## 3. Asenna ensin kevyt testiversio

Valmiit tiedostot:
- [esp8266-field-minimal.yaml](../examples/esp8266-field-minimal.yaml): neljä perussensoria.
- [esp8266-field-full.yaml](../examples/esp8266-field-full.yaml): kaikki 23 valinnaista HA-entiteettiä.
- [secrets.example.yaml](../examples/secrets.example.yaml): mallipohja salaisuuksille.

Kopioi kevyt YAML ESPHome Device Builderiin (uusi laite tai olemassa olevan laitteen asetustiedoston varmuuskopioinnin jälkeen). Uuden laitteen `secrets.yaml`:ssa täytä wifi_ssid, wifi_password ja oma satunnainen 32 tavun Base64 API-avain (`openssl rand -base64 32` tai ESPHomen luoma avain). Älä jaa avaimia, Wi-Fi-salasanaa tai salaisuuksia. Jos laite on jo käytössä, älä vaihda toimivia avaimia tai OTA-asetuksia tarpeettomasti. Esimerkki käyttää ESPHome 2026.9+:n salattua OTA:ta; vanhalla firmwarella ensimmäinen asennus USB:llä Oumanista irrotettuna. Säilytä vanhan laitteen nykyinen OTA-konfiguraatio, jos päivität OTA:lla. Älä lisää salauslohkoa vanhaan laitteeseen suoraan ilman yhteensopivaa päivityspolkua.

Tarkista YAML (Validate), käännä (Install), asenna USB:n kautta, varmista ESP:n käynnistyminen ja UART ennen Oumaniin liittämistä. HA:ssa lisää ESPHome-laite tarvittaessa kohdassa Asetukset → Laitteet ja palvelut → Lisää integraatio → ESPHome. Käytä laitteen omaa osoitetta ja API-avainta.

Oletuksena lähde on GitHubin main, joka sisältää PR9:n. Ohjeen laadintahetken main-commit `c1a237a4017985324c7ed075205a52d0f0e9fa86`; merkitse testissä käytetty commit, jos main on muuttunut. Git-lähde päivitetään käännöksen yhteydessä.

## 4. Perustesti

- Katso ESPHome Logs. Odota identiteettiproben tulosta, esim. `Probe: EH-203 firmware 1.43`. Muusta kuin 2.15:stä annettava provisional-varoitus on odotettu; firmwarea ei sen perusteella suljeta pois.
- Vertaa HA:n ulkolämpötilaa, L1-menovettä, L1-huonetta (jos käytössä) ja käyttöveden menovettä LCD:hen. Normaali mittausväli 60 s. Ei tarvitse muuttaa Oumanin lämpötiloja.
- Seuraa lokia muutama minuutti. Tarkista, ettei toistuvia timeout-, invalid frame- tai watchdog/reset-virheitä esiinny. Yksi poikkeama ei vielä osoita juurisyytä.
- Jos perusmittaukset eivät toimi, älä laajenna testiä. Varmista TX/RX, maa, 4800 8N1, kortin pinnit, ettei toinen ohjelma lähetä samalle portille. Katso myös mahdollinen `Logger` / UART-pinnien ristiriita.

## 5. Laajempi testi

Kun perustesti toimii, käytä täyttä esimerkkikonfiguraatiota tai lisää siitä valinnaiset sensorit nykyiseen YAML:iin. Käytä edelleen samaa ESP-laitenimeä, avaimia ja toimivia pinnejä. Kaikkien entiteettien tavallinen kyselyväli on 60 s; käyrien ja konfiguraation testiväli 60 s. Tuotantokäyttöön voidaan myöhemmin valita harvemmat välit. ESP8266:n resurssi- ja ajoitusrajoitukset ovat vielä tutkimatta.

| Toiminto | Odotusarvo |
|---|---|
| T1–T11 | LCD:n mukaiset käytössä olevat lämpötilat. T6 vain yksiselitteisessä lämpötilaroolissa. |
| L1/L2 tavoite | Oumanin korjattu tavoitelämpötila; verrattava LCD:n Yhteisvaikutus-arvoon, jos saatavilla. |
| LV-asetusarvo ja venttiili | LCD:n asetusarvo ja ohjausprosentti, ei mitattu venttiiliasento. |
| L1/L2 venttiili | Jänniteohjauksessa prosentti, kolmitilassa Unknown/Tuntematon. |
| Releet | Ohjaustieto 0/1, ei kosketinten fyysinen palaute. |
| Säätökäyrät | 2.xx: JSON mode 3 tai 5, vertaa LCD:hen. 1.xx: jos ID65/66 hylätään, ehdollinen ID12/14-kolmipistefallback voi antaa provisional:true; vertaa erityisesti nämä arvot LCD:hen. |
| Peruskäyrälämpötila | ESP:n lineaarinen arvio raakaa ulkolämpötilaa käyttäen; ei Oumanin korjaamia tavoitearvoja. |

Puuttuville, irrotetuille tai hylätyille mittauksille Tuntematon voi olla odotettu; samoin kolmitilaventtiileille. Kaikkia vanhojen firmwarejen kenttämerkityksiä ei ole varmennettu. Testaa vain käytössä olevia toimintoja; käytössä olevassa lämmitysjärjestelmässä ei tarvitse vaihtaa toimilaitetyyppiä, käyriä, releitä tai tehdä sähkökatkotestiä. Jos järjestelmä on erillisessä turvallisessa testipenkissä, asetusten muutokset voi testata LCD:llä ja palauttaa. Älä tee muutoksia tuotantosäätimeen pelkästään testaamisen vuoksi.

## 6. Palaute

Lähetä lyhyt raportti (myös epäonnistunut käännös on arvokas):

```text
ESP8266-kortin malli:
ESPHome-versio:
Ouman-firmware:
Komponentin commit tai testipäivä:
UART-pinnit / RS-232-moduuli:
YAML: kevyt / täysi (ei salaisuuksia)
Käännös: OK / virhe
ESP:n käynnistyminen ja Oumanin LCD: OK / ongelma
HA-mittaukset ja LCD-vertailu:
Käyrät (mode, provisional, LCD-vertailu):
Lokivirheet tai uudelleenkäynnistykset:
Testin kesto:
Muut havainnot:
```

Liitä tarvittaessa muutama minuutti lokia ja HA-kuvakaappaus. Peitä SSID, salasanat, API-/OTA-avaimet, IP-osoitteet ja muut tunnistetiedot. Käännösvirheestä riittää ensimmäinen varsinainen virhe ja siihen liittyvät rivit. Raportti voi olla yksityinen tai GitHubin [Issues](https://github.com/ollavarma-create/ha-esphome-ouman-eh203/issues) -sivulla.

ESPHome-viitteet: [UART](https://esphome.io/components/uart/), [salattu OTA](https://esphome.io/components/ota/esphome/), [external components](https://esphome.io/components/external_components/).
