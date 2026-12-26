# Volkan Deck — kararlar ve pinler

## Donanım
- LilyGO T-Display-S3 (ESP32-S3R8, 16MB Flash / 8MB OPI PSRAM, 1.9" 320x170 ST7789 8-bit paralel, dokunmatik DEĞİL)
- KY-040 döndürgeç, 2 × MX switch + 1u tuş kapağı (A/B; henüz alınmadı), Efcell 2000 mAh 3.7V Li-Po, 2 pin JST 1.25 mm uzatma kablosu
- Kartın arkasına pin başlıkları lehimli (Dupont ile bağlanıyor)

## Kullanım modeli: uygulama başlatıcı
- Döndürgeç listesi: [Ana sayfa] + uygulamalar. Sağa/sola: gezinir; basma: seçili uygulamayı açar (ana sayfada isteğe bağlı uygulama); uzun basma (0,7 sn): ana sayfaya dön
- A ve B butonları: atanan uygulamayı doğrudan açar (hızlı açma)
- Kartın kendi tuşları (v1.1.1'den itibaren yer değiştirdi): GPIO 0 (BOOT) = güç (kısa: ekran kapat/aç, 2 sn: derin uyku, tekrar basınca uyanır), GPIO 14 = reset (bırakınca ESP.restart; yalnız firmware çalışırken, yükleme modunda etkisiz)
- Kapanma (2026-10-05): yazılımsal güç kesici yok; kapalı durum derin uykudur, USB takılıyken kart hâlâ güç çeker. GPIO0 RTC pull-up açık / pull-down kapalı, RTC çevre birimi açık; tuş kesintisiz 80 ms bırakılmadan EXT0 (LOW) kurulmaz. Arka ışık GPIO38 ve LCD güç GPIO15 LOW tutulur; diğer uyandırma kaynakları temizlenir, BLE durdurulur, USB bağlantısı kesilir
- Kapalı durum RTC_NOINIT_ATTR içindeki 32 bit işaretle korunur: setup'ın ilk kontrolü, işaret varken POWERON ve EXT0 dışındaki reset/uyanışlarda ekranı açmadan sessizce yeniden uyutur (USB-Serial-JTAG DTR/RTS, watchdog, RTC belleği korunmuş brownout dahil). Gerçek EXT0 veya POWERON işareti temizler; GPIO0/LCD RTC hold ve RTC yapılandırması, arka ışık hold normal açılışta bırakılır. CDCOnBoot nedeniyle Arduino çekirdeği USB'yi setup'tan önce başlatır; sessiz yolda hemen bağlantısı kesilir, firmware HID/seri başlatmasına ulaşılmaz. ROM yükleme modu veya RTC belleğini kaybettiren güç düşüşü yazılımla engellenemez
- Donanım doğrulaması bekliyor: pil/USB'de uzun basma → kapalı kalma → tekrar tuşla uyanma, masaüstünün 3 sn bağlantı denemeleri, DTR/RTS resetleri, watchdog/brownout sonrası RTC işareti ve ekran/arka ışık seviyeleri; kapalı akımı ölçülmeli
- Boşta kalınca ana sayfaya dönüş (varsayılan 60 sn). Karartma ve otomatik kapanma kabloda ve pilde ayrı (v1.5.1): device.dimAfterUsb / sleepAfterUsb (varsayılan 30 sn / kapalı), device.dimAfter / sleepAfter (pilde, varsayılan 30 sn / 5 dk); 0 = kapalı. Kablo = USB'ye bağlı ya da şarj oluyor
- Ekran teması (2026-10-05): device.theme = auto (varsayılan) / dark / light. Koyu: saf siyah zemin, nötr griler; açık: kırık beyaz kasaya uygun sıcak beyaz. device.lightFrom = 420 (07:00), device.darkFrom = 1140 (19:00), yerel gece yarısından sonraki dakika; 0..1439 ile sınırlı. Eski config bu varsayılanları alır.
- Otomatik tema: açık başlangıcı dahil, koyu başlangıcı hariç; açık başlangıcı daha geçse gece yarısını aşan aralık, başlangıçlar aynıysa tüm gün koyu. Saat masaüstünün `stats.time` (epoch + tz) verisinden, arada millis ile ilerler; ilk saat gelene kadar koyu. Açılışta ve ayar değişince uygulanır, döngüde 3 sn’de bir denetlenir; değişince tam ekran çizilir (kapatma/reset yazıları da aynı palet).
- Ekran 180° çevirme: Cihaz ayarları → "Ekranı 180° çevir" (device.flip)

## Medya ve Ses/parlaklık sayfaları (v1.3.0, 2026-10-05)
- 2026-10-06 (v1.5.3): Döndürgeç ve A/B ile Spotify, Apple Music veya YouTube Music açılınca etkin Medya sayfasına geçilir; oynatıcı yalnız oturum için sabitlenir, pages.media.player değişmez. Ad ve launch.value/path/mac üzerinde büyük-küçük harf duyarsız tanıma cihazda yapılır. pages.media.launch (none / spotify / music / ytmusic, eski ayarda none) çalan uygulama yokken masaüstü uygulamasının açacağı oynatıcıdır; oturum sabiti önce gelir. Oynatıcı yokken açma seçilmişse masaüstü ctl:app bildirir; yeni masaüstü companion.mediaLaunch:true yeteneğini bildirir, böylece ilk durum yanıtından önce de sabit oynatıcıya oynat iletilir; eski masaüstünde eksik yetenek false sayılır. Mevcut evt media ve HID yolu korunur, masaüstü yokken kararı işletim sistemi verir.
- Döndürgeç listesi: [Ana sayfa] [Medya] [Ses ve parlaklık] + uygulamalar (pages.media.enabled / pages.system.enabled)
- Medya: oynatıcı çipleri (Spotify / Apple Music / YouTube Music), şarkı, sanatçı, süre çubuğu, ses. Bas: oynat/duraklat · A: önceki · B: sonraki · basılı tut: ses modu (çevir: ses, 6 sn sonra çıkar) · çift bas: oynatıcı değiştir (oto → Spotify → Apple Music → YouTube Music). Varsayılan: pages.media.player
- Medya sayfasında kalma: pages.media.stay (bool, varsayılan true; eski config'te eksikse de true). Medya ayarındaki "Medya sayfasındayken ana sayfaya dönme" açıkken yalnız Medya sayfasında home.returnAfter atlanır; karartma ve pilde otomatik kapanma aynen devam eder. Kapatılırsa normal ana sayfaya dönüş süresi uygulanır
- Ses ve parlaklık: iki satır. Bas: ayar modu ses ↔ parlaklık · çevir: değer (ses %2, parlaklık %5) · basılı tut: çık · A: sessiz · B: satır değiştir
- Masaüstü uygulaması yoksa cihaz HID tüketici tuşları gönderir (oynat/duraklat, ileri, geri, ses ±, sessiz, parlaklık ±); BLE rapor haritasına rapor 2 eklendi (Bluetooth'ta yeniden eşleştirme gerekebilir)
- Windows: win-helper.ps1 sürekli açık (SMTC medya oturumları, Core Audio, WMI + DDC/CI parlaklık; parlaklık 10 sn'de bir okunur). Tarayıcı oturumları YouTube Music sayılır
- macOS: AppleScript (Spotify, Music; Chrome/Edge/Brave/Safari'de music.youtube.com sekme adı; ses), parlaklık JXA + DisplayServices (MacBook Air'de denendi, çalışıyor). YouTube Music kontrolü medya tuşuyla
- Ekran fontlarında yalnız ASCII + Türkçe harfler var; şarkı adları uygulamada sadeleştirilir (é → e)
- Albüm kapağı (v1.3.2): macOS'te Spotify artwork URL, Music yerel artwork verisi; yoksa iTunes Search API. Windows'ta seçili Spotify/Apple Music SMTC oturumunun thumbnail'ı. Parça değişince arka planda alınır, 64×64 RGB565 olarak USB'den gönderilir; tarayıcı/YouTube Music için kapak yok

## Ana sayfa
- Sol: 128x128 animasyon alanı (hazır: fan [CPU sıcaklığıyla hızlanır], radar, nabız, ekolayzer; veya kullanıcı GIF'i → RGB565 kareler, en fazla 60, /anim.bin)
- GIF kalıcı (v1.2.1): yükleme doğrudan flash'a yazılır (/anim.tmp → /anim.bin), config'e home.anim.kind="custom" kaydedilir; açılışta PSRAM'e, olmazsa RAM'e (≤96 KB) yüklenir, o da olmazsa kareler flash'tan akıtılır
- GIF'in kendi kare süreleri (v1.3.1): kare süreleri eşit değilse (ör. hareketler arasında uzun bekleme) ayar sayfası `anim_begin` içinde `delays` (ms, kare başına) gönderir; /anim.bin başlığında bayrak bit0 = süre tablosu var (başlıktan sonra n × uint16). Süre tablosu yoksa sabit kare/sn kullanılır. Süre tablosu varken `fps` yalnız tasarruf hızını sınırlar (`ecoAnimFps = min(animFps, ecoFps)`); 2026-10-06'dan beri ayar sayfası onu ortalamadan değil en kısa kareden hesaplar, yoksa uzun beklemeler ortalamayı ~1 kare/sn'ye düşürüp tasarrufta animasyonu donduruyordu. GIF 60 kareden uzunsa kare atlanır ve süre tablosu gönderilmez
- Animasyonun altı: A/B tuşlarına atanmış uygulamaların ikonu + adı (v1.3.0'da harf yerine ikon; yeni yerleşimde üst üste iki satır olduğu için A/B harfi de yeniden gösteriliyor)
- Sağ: iki kart yuvası (v1.4.0, home.cards, varsayılan cpu + gpu; 186×76 / 186×75). Her yuvaya ayar sayfasında biri seçilir; veriyi masaüstü uygulaması USB'den `stats` ile gönderir. Cihaz Wi-Fi kullanmaz
  - CPU / GPU: büyük °C, ad (home.cpuLabel/gpuLabel boşsa bilgisayardan gelen ad), başlıkta güç W ve yük %, ikinci satırın sağında GPU fan % + VRAM (5,2/12 GB) / CPU GHz, son 40 sıcaklığın çizgisi, 0–110 °C çubuk; sarı/kırmızı eşikler (CPU 85/95, GPU 80/87). Sıcaklık gelmezse (sürücü yok, Intel Mac) büyük rakam yük % olur, sağda "sıcaklık okunamıyor"
  - Saat: ortada büyük SS:DD (24 saat), altında Türkçe tarih ("Pzt 5 Eki"); `time` (epoch + tz) gelir, arada millis ile ilerler
  - Hava durumu: şehir, durum adı, WMO kodundan vektör ikon (açık, parçalı bulutlu, bulutlu, sis, yağmur/çisenti, kar, gök gürültüsü; yalnız gündüz), büyük °, sağda en yüksek / en düşük (▲/▼), başlıkta yağış %. Şehir ayar sayfasında Open-Meteo şehir aramasıyla seçilir (home.weather {city, lat, lon}, varsayılan İstanbul); cihaz city'yi yalnız veri gelmeden önce etiket olarak kullanır
  - Döviz: USD ve EUR iki satır, TL karşılığı 2 ondalık (virgüllü), sağda önceki güne göre % değişim (yeşil ▲ / kırmızı ▼, değişim yoksa gri)
  - Ağ: büyük indirme hızı (Mb/s; 1 Mbit/s altında kB/s, 1000 üstünde Gb/s), altta yükleme, başlıkta ping (yeşil < 40 ms, sarı < 100, kırmızı), indirme çizgisi (0 tabanlı)
  - Eskime: cpu/gpu/net 5 sn, hava/döviz 2 saat; eski veya null alan "-" gösterir (uydurma değer yok). Uygulama kapalıysa kartta "Masaüstü uygulaması kapalı", açıksa "Veri bekleniyor…"
- Eski sıcaklık yolu v1.4.0'da kaldırıldı: cihazın Wi-Fi ile LibreHardwareMonitor data.json okuması (Sensors.h), sensors.* ayarları, sensor_test / temps komutları ve temps olayı. Eski config'teki sensors nesnesi yok sayılır; get_config yanıtından ve set_config kaydından silinir (Wi-Fi şifresi dahil)
- Ana sayfa veri kaynağı: masaüstü `app/stats.js` → USB `stats` (firmware ≥1.4.0). Windows NVIDIA GPU: sürücüyle gelen `nvidia-smi` sürekli CSV akışı; AMD/Intel GPU desteği henüz yok. CPU yükü `os.cpus()` farkları; desteklenmeyen alanlar `null`.

## Ekran yerleşimi (2026-10-05, "her pikseli kullan")
- Kural: dış kenar 2 px, paneller arası 2 px; paneller çizgiyle değil zemin tonuyla ayrılır (koyu SC_PANEL 1.20.1'den beri #000000, önce #0F1012 / SC_BG #000000; açık #ECE8E0 / #FAF8F3). Seçili/odaklı alan çerçeve yerine renk tonuyla gösterilir (amber karışımı)
- Üst renkli 3 px çizgi kaldırıldı; sayfa rengi artık sayfa sayacının önündeki 8 px noktada. Durum satırı y 0..13 (eskiden 0..23), içerik y 15..167
- Ana sayfa: animasyon 128×128 sol üst köşede (2,2), köşe yarıçapı 8 aynı; durum satırı animasyonun sağında (sayaç x 134). A/B satırları animasyonun altında üst üste (A üstte; harf + ikon + ad, 128×17). CPU/GPU kartları 186×76/75 (eskiden 174×62); sıcaklık 36 px
- Uygulama sayfası: ikon r 33 (eskiden 31), yan ikonlar r 21, ad tam genişlikte; A/B yuvaları 157×26, alt kenara yaslı
- Medya: çipler y 16, kapak 64×64 (2,37), başlık/sanatçı/süre çubuğu yanında; sabitlenen oynatıcı çipi çerçeve yerine kendi renginde soluk dolgu; ses kendi panelinde (86×62), % 18 px kalın; ses modunda panel amber tonlu
- Ses ve parlaklık: iki satır 316×76/75, değer 36 px, çubuk 8 px; odaklı satır amber tonlu (çerçeve yok)
- Bildirim (toast): çerçeveli siyah kutu yerine dolu amber hap, alt kenarda (y 142..167)
- 36 px font: Fonts.h `fN36`, Inter SemiBold, yalnız " %+,-./0-9:" (8,6 KB; v1.4.0'da saat ve ondalıklar için ":,." eklendi, eski glifler aynı); üretimde mevcut fontların VLW kuralları (asc = boy, glif genişliği = ilerleme) kullanıldı. Diğer yazılarda en küçük boy yine 9 px
- Simülatör (web/body.html) aynı koordinatları ve koyu/açık paletleri kullanır; otomatik tema tarayıcının yerel saatine göre 3 sn’de bir denetlenir. Cihaz ayarları → Ekran teması; otomatik seçilince iki HH:MM başlangıç alanı açılır. Sayfa/marka, oynatıcı ve kullanıcı uygulama renkleri sabit; dolgularda kontrasta göre beyaz/koyu yazı, soluk renklerde mevcut zemin/panel ile karışım. Hazır Icons.h ikonları alfa maskesi; albüm kapağı, uygulama ikon görselleri ve kullanıcı GIF kareleri değiştirilmez

## Uygulama ekleme
- "Bilgisayardan seç…" veya sürükle-bırak: .exe (PE'den ikon + ad), .lnk, .url
- Masaüstü uygulamasında dosya yolu da kaydedilir (app.targets.win); macOS'te .app seçilir veya Finder'dan sürüklenir (app.targets.mac)
- Uygulama başına "Arka planda aç" (app.bg): Windows start /MIN, macOS open -g

## Uygulama açma (karar 2026-10-05)
- Kullanıcı Windows arama veya Çalıştır (Win+R) kullanılmasını istemiyor: uygulamalar yalnızca masaüstü uygulaması tarafından sistem çağrısıyla açılır
- Masaüstü uygulaması kapalıyken cihaz yazmaz, "Volkan Deck uygulaması açık değil" gösterir; klavye yedeği (Win+R / Başlat / Spotlight) yalnızca device.kbFallback açılırsa (varsayılan kapalı)
- Görev çubuğu (Win+1..9) ve kısayol tuşu yöntemleri klavyeyle gönderilmeye devam eder
- Yöntem adları masaüstünde: "Dosya, adres veya komut" (run) ve "Uygulama adı" (search → Başlat menüsü kaydı, arama UI'si yok)

## Masaüstü uygulaması (Windows + macOS) — 2026-10-05
- Electron 44.5.1, tek kod tabanı; ayar sayfası pencere içinde (Web Serial; ana süreç VID 0x303A portunu kendisi seçer, 3 sn'de bir otomatik bağlanır)
- Cihaz → {"evt":"launch","app","name","method","value","path","mac"}; uygulama yerel ayardan targets/bg'yi tamamlar
- Windows: .exe → CreateProcess (cwd = klasörü); .lnk/.url → ShellExecute (openPath); adres → openExternal; komut → doğrudan exe ya da cmd start (App Paths); ad → Get-StartApps + shell:AppsFolder; bg → start /MIN
- macOS: open / open -a / mdfind; bg → open -g
- Kalp atışı {"cmd":"companion","os":"win|mac"} 2 sn'de bir; firmware 6 sn içinde aldıysa ve port açıksa (DTR) doğrudan açar
- Windows CPU sıcaklık/güç: PawnIO **2.2.0** + LibreHardwareMonitorLib **0.9.6** (.NET Framework paketi, MPL-2.0); eski web sunucusu kurulumu yok. LHM 0.9.5’te PawnIO’ya geçti. PawnIO sürücü DACL’si SYSTEM/yönetici erişimi gerektirdiği için uygulamada tek seferlik “CPU sıcaklığı için sürücüyü kur” adımı vardır. SHA-256 + Authenticode doğrulamasından sonra aynı UAC içinde SYSTEM sensör görevi oturum açılışına kaydedilir; Electron normal kullanıcı olarak kalır.
- Sensör görevi `%ProgramFiles%\VolkanDeckSensors\<SID>` içindeki yöneticiye ait salt okunur kod/DLL’lerle CPU paket sensörünü okur; `%ProgramData%\VolkanDeckSensors\<SID>\readings.json` kullanıcıya yalnız okuma izniyle sunulur. Ağ dinleyicisi/komut kanalı yok; beş saniyeden eski ya da hatalı değer `null`. Görev uygulama kapalıyken de çalışır; kaldırmak için yönetici PowerShell’de `Get-ScheduledTask 'VolkanDeckSensors-*' | Unregister-ScheduledTask -Confirm:$false`, ardından korumalı sensör klasörlerini silin. PawnIO ayrı olarak Windows uygulama listesinden kaldırılabilir.
- Apple Silicon macOS: MIT lisanslı **macmon 0.8.2**, `macmon pipe -i 1000` JSON akışı (sudo yok), CPU/GPU sıcaklık/yük/güç ve GHz; GPU adı Apple çip adı. İndirme arşivi SHA-256 ile sabitlenir, ikili ad-hoc imzalanıp `codesign --verify --strict` ile doğrulanır. Intel Mac veya sensör hatasında `os.cpus()` yükü, sıcaklıklar `null`.
- Ağ: aktif loopback dışı arayüzlerin byte farkları → Mbit/s; Mac `netstat -ibn`, Windows ayrı küçük PowerShell/.NET yardımcısı. Ping her 5 sn’de 1.1.1.1:443 TCP bağlantı süresi (yedek 8.8.8.8).
- Hava: [Open-Meteo](https://open-meteo.com/en/docs) güncel °C/WMO kodu ve bugünün max/min/yağış olasılığı, `home.weather.lat/lon` seçilince, 15 dk önbellek. Kur: [Frankfurter v2](https://frankfurter.dev/) ECB verisi, USD/TRY + EUR/TRY ve önceki yayımlanan iş gününe göre %, 30 dk önbellek. Anahtar gerekmez; Electron `net.fetch`, 10 sn timeout, hatada son iyi veri (2 saate kadar).
- İkili/DLL dosyaları ilk kullanımda kullanıcı veri klasörüne sabit SHA-256 ile indirilir; repo ve GitHub `app/` güncellemesi küçük kalır. Kaynaklar, hash’ler, bağımlılıklar ve doğrulama notları: `app/vendor/README.md`. CPU/GPU/net yaklaşık 1 sn, saat bağlantıda + 60 sn; yavaş gruplar ayrıca ilk yanıt geldiğinde gönderilir. Medya/sys/kapak akışından bağımsızdır.
- Çarpıya basınca kapanmaz, arka planda çalışır: Windows'ta sistem tepsisi simgesi (+ görev çubuğu durumu), macOS'te yalnız menü çubuğu simgesi (Dock'ta görünmez; accessory modu). Simge bağlantı durumunu gösterir (dolu / yarım / boş)
- İlk açılışta "bilgisayar açılınca başlat" açık
- Dağıtım: VolkanDeck-kurulum.zip (Windows-Kur.bat / Mac-Kur.command Electron'u GitHub'dan indirip kurar). Mac'te /Applications/Volkan Deck.app kurulu; güncellemeler Contents/Resources/app'e yazılıyor
- macOS 27'de app.getFileIcon ana süreçte çöküyordu; ikon artık plutil + sips ile .icns'ten okunuyor
- Kaynak: GitHub volkangokyar01/deck-app (app/main.js, preload.js, companion.js — ayar sayfasının IIFE'sine gömülür, tools/build.py)
- Sınır: doğrudan açma USB'de; v1.6.0'dan itibaren kablo bu bilgisayara takılı değilse Bluetooth veri kanalıyla da (aşağıda)

## Bluetooth veri kanalı (v1.6.0, 2026-10-06)
- Önceden Bluetooth yalnız HID klavye + medya tuşuydu; ayarlar, stats, medya ve launch olayları yalnız USB seri porttan gidiyordu
- Yeni GATT servisi 7d9a0001-5c2e-4b7a-9f3d-1a6c0de5d001: RX 7d9a0002 (write / write without response, şifreli bağlantı ister), TX 7d9a0003 (notify). İçerik USB ile aynı satır başına bir JSON
- Yanıt komutun geldiği yola gider; olaylar (launch, media, sys, input, select, status) USB'deki masaüstü uygulamasına, yoksa Bluetooth'takine
- İki bilgisayar aynı anda (biri USB, biri Bluetooth): ekranı USB'deki besler; Bluetooth'tan gelen stats / media / media_art / sys yok sayılır
- Cihaz bağlıyken de yayın yapar (en fazla 2 bağlantıya kadar), Windows'ta Web Bluetooth taraması bağlı cihazı bulabilsin diye. Yayın: görünüm 0x03C1 + HID ve Volkan Deck servis UUID'leri; ad tarama yanıtında
- hello yanıtında via ("usb" / "ble") ve Bluetooth'ta mtu; uygulama yazmaları mtu-3'e (en çok 240) böler, hello'dan önce 20 bayt
- Masaüstü uygulaması: önce USB; kablo yoksa 12 sn'de bir Web Bluetooth ile servis UUID'si üzerinden arar (ana süreç seçiciyi kendisi kapatır, 8 sn'de bulamazsa vazgeçer). Kablo takılınca USB'ye geçer. Bağlantı ayarı "Sadece USB" ise Bluetooth denenmez
- Bluetooth'ta yapılmayanlar: firmware yükleme (dfu → usb_only), animasyon yükleme (uygulama engeller)
- macOS: Electron'un Info.plist'inde NSBluetoothAlwaysUsageDescription var; Mac-Kur.command Türkçe açıklama yazar

## Firmware (v1.20.0)
- Arduino-ESP32 3.3.12, kart lilygo_t_display_s3, USB-OTG (TinyUSB) + CDC on boot, özel partitions.csv (4 MB app0 + 12 MB LittleFS)
- Kütüphaneler: LovyanGFX 1.2.x, ArduinoJson 7.4, NimBLE-Arduino 2.5.1
- Yükleme: ayar uygulamasında "Firmware yükle" (esptool-js 0.7.0, bin'ler HTML'e gömülü)
- Yükleme sonrası yeniden başlatma (2026-10-05): dfu komutu kalıcı "zorla indirme" bayrağı (RTC_CNTL_OPTION1) bırakıyordu ve esptool-js RTS ile sıfırlamıyordu → kart yükleme modunda kalıyordu. Artık bayrak temizlenip RTC watchdog ile yeniden başlatılıyor, yedek olarak RTS darbesi
- v1.0.1 / 1.0.2: USB seri okuma ayrı görevde; PSRAM yedeği; status olayında rx / satır / psram
- v1.1.0: companion / temps komutları, launch olayı, launch.path / launch.mac, device.host (win/mac)
- v1.1.1: güç ve reset tuşları yer değiştirdi (güç GPIO 0 / BOOT, reset GPIO 14)
- v1.2.0: device.kbFallback (varsayılan kapalı) — masaüstü uygulaması yoksa Win+R / arama / Spotlight yazılmaz
- v1.2.1: ana sayfa GIF'i kalıcı (flash'a akışla yazma, açılışta yükleme)
- v1.3.0: Medya ve Ses/parlaklık sayfaları, HID tüketici tuşları, ana sayfada A/B ikonları, CPU/GPU başlıkları
- v1.3.1: ana sayfa GIF'i kare başına süreleri korur
- v1.3.2: medya sayfasında albüm kapağı
- v1.4.0: ana sayfada iki kart yuvası (cpu, gpu, clock, weather, fx, net) ve `stats` komutu; Wi-Fi / LibreHardwareMonitor yolu, sensor_test, temps kaldırıldı (Wi-Fi kitaplığı çıkınca program ~1,6 MB → ~0,96 MB). Yerleşim yenilemesi ve albüm kapağı da bu sürümde
- v1.4.1: döndürgeç yön değiştirince ilk tık kaybolmuyor (açılışta gerçek pin durumu, her tık yuvasında sayaç sıfırlanır)
- Gözlem (2026-10-02): v1.0.0 kartta komutlara yanıt vermedi (RX). Sonraki sürümlerin kartta doğrulanması bekleniyor

## Kasa v4 (güncel) — case/v4
- Elgato Stream Deck Mini tarzı kompakt kama: bütün kontroller tek eğimli yüzde (55°); ekran üstte, altında A (x −33) / B (x −11) MX ve döndürgeç (x +27, düğme Ø30 × 18); kartın tuşları ekranın solunda
- 100 × 85 × 68 mm; ön görünüş köşeleri R10, yüz kenarı 45° pah, ekran çevresinde ince çizgi oluk, pahlı pencere
- Arka düz gömme kapak (76 × 37), 4 kanca; pil tabanda köpük bantla (62 × 37 × 14 alan)
- Pin alanı: PCB arkasından 25 mm boş; klipsler yalnız kart uçlarında
- USB-C sol duvar, 14 × 9 delik (tepesi 45° sivri) + ~13 mm kanal
- Bambu Studio (2026-10-02): 0.12mm High Quality @BBL P2S, PLA Basic, dokulu PEI; dikiş "Arka", gövde 180° çevrili; 4 sa 45 dk, 82,9 g
- Kaynak case/v4/deck_case4.py

## Eski kasalar
- v3: tek gövde kama, 5° tuş güvertesi + 60° ekran; 126 × 114 × 70
- v2: açılımlı taban + A çerçeve kule; estetik bulunmadı, kancalar pinlerle çakışıyordu
- v1.1: 74,5 × 80 × 60 mm, ekran 60°
- v1.5.1: karartma ve otomatik kapanma kabloda / pilde ayrı ayarlanır, ikisi de kapatılabilir (dimAfterUsb, sleepAfterUsb; eski config'te kablo = eski karartma süresi, kapanma yok)
- v1.5.2: Ses ve parlaklık sayfasında mikrofon satırı, B tuşu varsayılan mikrofonu kapatır / açar (sys.micMute / evt sys micMute; Windows Core Audio capture mute, macOS giriş seviyesi 0 ↔ önceki seviye). Yeni "Widgetlar" sayfası (pages.widgets.enabled / cards, 1–4 kart; yerleşim 1: tam, 2: alt alta, 3: üst geniş + alt iki, 4: 2×2), döndürgeçte ana sayfadan hemen sonra, boşta ana sayfaya dönmez
- v1.6.0: Bluetooth veri kanalı (masaüstü uygulaması kablosuz da bağlanır)
- v1.6.1: Bluetooth gönderimi ayrı görevde (kuyruk 24); BLE alma geri çağrısı kuyrukta beklemez. 1.6.0'da ana döngü notify için bekliyor, NimBLE görevi de kuyrukta beklediği için menüler yavaşlıyor, stats/sys satırları düşüyordu
- v1.6.2: firmware sürümü değişince eşleşmiş bilgisayarlara GATT "service changed" bildirimi (NVS vdble/fw); macOS eski servis listesini önbellekte tutuyordu. Uygulama Bluetooth'u USB'den önce dener (requestDevice taze kullanıcı etkinliği ister) ve hataları günlüğe yazar

## Pinler
| Parça | Pin | GPIO |
|---|---|---|
| KY-040 | CLK / DT / SW | 1 / 2 / 10 |
| KY-040 | + | 3V3 (5V değil) |
| Buton A / B | → GND | 11 / 12 |
| Güç tuşu (kart, BOOT) — v1.1.1+ | | 0 |
| Reset tuşu (kart) — v1.1.1+ | | 14 |
| LCD güç (pilde) | | 15 HIGH |
| LCD arka ışık (PWM; uykuda LOW) | | 38 |
| Pil ölçümü | | 4 (×2 bölücü) |

## Seri protokol
115200 baud, satır başına bir JSON. Komutlar: hello, get_config, set_config, launch, companion, stats (v1.4.0+, yanıt yok; gruplar isteğe bağlı, alanlar null olabilir: cpu {name, temp, load, power, clock}, gpu {+ fan, vram, vramTotal}, net {down, up Mbit/s, ping ms}, weather {city, temp, code WMO, hi, lo, rain}, fx {usd, eur, usdChg, eurChg}, time {epoch UTC sn, tz sn}), media (player, name, title, artist, playing, pos, dur, ctl app|keys, artKey), media_art (key, w=64, h=64, data=base64 RGB565 little-endian; boş key kapağı temizler), sys (vol, mute, bright), anim_begin, anim_data, anim_end, icon_set, dfu, restart. Olaylar: evt=input, select (home/media/system/uygulama id), launch, media (action play_pause|next|prev|select, player), sys (vol | bright | mute), status (fw, rx, lines, psram).

## 2026-10-06 — Boşta tasarruf (firmware 1.6.3)

Kabloda `device.ecoAfterUsb=60`, pilde `device.ecoAfter=30` saniye; 0 kapalı, sınır 3600. Karartma/kapanmadan bağımsızdır. Masaüstü verisi kullanıcı girdisi sayılmaz. `device.dimLevelUsb` / `device.dimLevel`: normal parlaklığın %5–90’ı, varsayılan %17; karartılmış parlaklık en az %5, güç kaynağı değişince yeniden uygulanır (2026-10-06). `device.ecoFpsUsb` / `device.ecoFps`: 0–15 kare/sn (seçenekler 15, 10, 8, 4, 2, 1, Durdur; firmware 1.7.1 öncesi en çok 8), varsayılan 4; 0 son tamamlanan kareyi dondurur ve animasyon alanı yeniden çizilmez (2026-10-06). Eski ayarlarda da bu varsayılanlar geçerlidir. Boşta ana sayfa animasyonu seçilen hızla sınırlı ve yalnız kendi bölgesinde; periyodik tam ekran çizimi durur, saat dakika sınırında güncellenir. Encoder, A/B ve kısa güç girdisi önce CPU'yu 240 MHz'e döndürür; ilk eylem yutulmaz. Aktarım, ayarlama ve bildirim tasarrufu engeller. Döngü beklemesi 2 ms; light sleep yok.

ESP32-S3 için 80/240 MHz aynı 480 MHz PLL'den bölünür ve APB 80 MHz kalır ([IDF saat kodu](https://github.com/espressif/esp-idf/blob/v5.5.4/components/esp_hw_support/port/esp32s3/rtc_clk.c)). Arduino 3.3.12 saat değişimi FreeRTOS tick bölücüsünü günceller ([CPU HAL](https://github.com/espressif/arduino-esp32/blob/3.3.12/cores/esp32/esp32-hal-cpu.c)); S3 UART varsayılanı XTAL'dir ([UART HAL](https://github.com/espressif/arduino-esp32/blob/3.3.12/cores/esp32/esp32-hal-uart.c)). Bu cihazda `Serial` TinyUSB CDC'dir, UART baud ayarı gerekmez. PLL kapatılmadığından USB saatinin korunması beklenir; BLE için 80 MHz altına inilmez. Donanımda süreklilik henüz doğrulanmadığı için CPU geçişi varsayılanı açık `VOLKAN_ECO_CPU` bayrağıyla kapatılabilir. Sıcaklık ve ilk girdi gecikmesi README kontrol listesinde gerçek cihazla ölçülecek.

## 2026-10-06 — Tema başına animasyon (firmware 1.7.0)

"Kendi GIF'im" için iki yuva: koyu tema `/anim.bin`, açık tema `/anim_light.bin`. Cihaz temayı saate göre kendisi değiştirdiği için iki dosya da kartta saklanır ve çizim anında `themeAnim(lightTheme)` seçer; bir yuva boşsa iki temada diğeri oynar. `anim_begin` isteğe bağlı `"slot":"light"` alır (yoksa koyu), `anim_clear` bir yuvayı siler, `hello` yanıtında `anim` / `animLight` kare sayıları var. Koyu yuva hız ayarını (`home.anim.fps`) izler, açık yuva dosyadaki hızı ya da GIF'in kendi kare sürelerini kullanır. Eski firmware `slot`'u bilmediği ve koyu animasyonun üstüne yazacağı için ayar sayfası açık tema animasyonunu yalnız 1.7.0+ karta gönderir. Bellek: iki animasyon PSRAM'e sığar (en çok 2 × 60 × 32 KB); PSRAM yoksa her yuva kendi dosyasından kare kare okunur.

## 2026-10-06 — Outlook yeni posta bildirimi (firmware 1.8.0)

Masaüstü uygulaması Outlook'u izler; okunmamış sayısı artınca cihaza `{"cmd":"mail","subject":"…","unread":5,"new":1,"ms":10000}` gönderir. Cihaz tüm ekranı kaplayan bir bildirim gösterir ve bildirim `ms` kadar (en çok 120 sn) kalır. Bildirim açıkken A, B ve döndürgece basmak `{"evt":"mail","action":"open"}` gönderir, masaüstü uygulaması Outlook'u öne getirir. Çevirmek ya da uzun basmak bildirimi kapatır. Güç ve yeniden başlatma tuşları her zamanki gibi çalışır. `"ms":0` bildirimi kaldırır.

- Bildirim ekranı karartmadan ve tasarruftan çıkarır, ama kullanıcı girdisi sayılmaz: boşta sayaçları arkada işler, bildirim bitince ekran yine kararır. Bildirim sürerken karartma, tasarruf ve kapanma beklemeye alınır. Güç tuşuyla kapatılmış ekran açılmaz.
- İki bilgisayar aynı anda bağlıysa Bluetooth'tan gelen `mail` yok sayılır (ekranı USB'deki bilgisayar besler).
- macOS: Outlook'un Dock rozetindeki okunmamış sayısı `lsappinfo` ile 3 sn'de bir okunur. İzin gerekmez; klasik ve yeni Outlook'ta çalışır. Konu okunamaz, çünkü yeni Mac Outlook'ta AppleScript yok (Microsoft Ağustos 2026'da iptal etti). Outlook'ta Dock rozeti kapalıysa bildirim gelmez.
- Windows: ayrı bir PowerShell yardımcısı (`app/win-mail.ps1`) çalışan klasik Outlook'a COM ile bağlanır (Outlook'u hiçbir zaman kendisi başlatmaz). 3 sn'de bir tüm hesapların Gelen Kutusu okunmamış sayısını okur; konu yalnız sayı artınca, en yeni okunmamış postadan alınır. Yalnız `Subject`, `ReceivedTime`, `UnRead`, `UnReadItemCount` okunur; bunlar Outlook güvenlik uyarısı açmaz. Yeni Outlook (olk.exe) başka uygulamalara posta bilgisi vermez; desteklenmez, ayarlarda belirtilir. Outlook'u açmak: App Paths'te OUTLOOK.EXE varsa `outlook.exe /recycle` (açık pencereyi öne getirir), yoksa Başlat menüsündeki Outlook.
- İzleme yalnız özellik açıkken ve 1.8.0+ bir kart doğrudan açma modunda bağlıyken çalışır. Outlook açıldıktan sonraki ilk 20 sn eşitleme sayılır, bildirim verilmez. Bağlantı yokken gelen posta sonradan gösterilmez.
- Ayarlar masaüstü uygulamasında (`state.json` → `mail`: `enabled`, `seconds` 5/10/15/30/60, `subject`), cihaz ayarına girmez. Konu `devText` ile cihaz fontlarına indirgenir (en çok 90 karakter), cihazda iki satıra kelime sınırından bölünür.

## 2026-10-06 — "Cihaza yaz" kartı yeniden başlatıyordu (firmware 1.8.1)

Windows'ta ayar yazınca kart yeniden başlıyor, ayar kaydedilmiyordu. Kart boşta tasarruftayken (80 MHz) gelen `set_config` önce `ecoSuspend()` ile CPU'yu 240 MHz'e çeviriyor, hemen ardından LittleFS'e yazıyordu; CPU geçişi donanımda doğrulanmamıştı. `VOLKAN_ECO_CPU` varsayılanı 0: tasarrufta çizim azaltma sürer, CPU frekansı değişmez.

Aynı sürümde:
- Bluetooth'ta her bağlantının kendi alma tamponu var; yanıt komutun geldiği bağlantıya, olaylar masaüstü uygulamasının bağlantısına (son `companion`) gider. Önceden iki bilgisayar (ör. Mac Bluetooth'ta, Windows yazarken) aynı tampona yazınca satırlar karışabiliyordu.
- Kırıntı: RTC_NOINIT'te son komut / aşama (`cmd:<ad>`, `apply`, `input`, `render`). Panik / watchdog / brownout sonrası `hello` yanıtında `crash` ("panic @ cmd:set_config" gibi) ve her zaman `reset`; uygulama günlüğe yazar ve bildirir.
- Uygulama her zaman önce USB'yi dener; `getPorts()` boşsa ana sürecin seçicisiz `requestPort` yanıtıyla kabloyu algılar. Bluetooth yalnız kablo yokken.

## 2026-10-06 — Bellek: "Cihaza yaz" panik veriyordu (firmware 1.8.2)

1.8.1'in kırıntısı Windows'ta `crash: "panic @ cmd:set_config"` gösterdi; aynı kayıtta `psram: 0`. Kartta PSRAM başlamıyor (qio_opi yapılandırması, `CONFIG_SPIRAM_IGNORE_NOTFOUND`), her şey ~320 KB iç RAM'de: 108 KB ekran sprite'ı, NimBLE, uygulama ikonları (uygulama başına 3,2 KB), kalıcı 24 KB seri tampon, 1.6.0'dan beri Bluetooth bağlantısı başına 24 KB tampon, 16 KB sabit dizi. `set_config` sırasında yeni `Settings` kurulurken eski ikonlar hâlâ bellekteydi ve `S = N` kopyası ikinci bir vektör ayırıyordu; vektör ayırması başarısız olunca firmware abort ediyordu.

Değişiklikler: `applyConfig` ikonları en başta bırakır ve `S = std::move(N)` kullanır; seri ve Bluetooth satır tamponları 1 KB'tan başlayıp yalnız uzun satırda büyür, satır bitince küçülür ve kuyruğa kopyalanmadan devredilir; Bluetooth bağlantısı kopunca tamponu serbest kalır; `anim_data` için 8 KB yalnız yükleme sırasında ayrılır, kapak doğrudan kapak tamponuna çözülür. Global RAM 90,8 KB → 74,4 KB. `status` ve `hello` artık `heap` / `block` (KB) bildirir; `set_config` kırıntısı aşama gösterir (save / apply / prune / reply). PSRAM'in neden başlamadığı donanımda ayrıca incelenmeli.

## 2026-10-06 — Komut dosyaları

Uygulama listesine komut dosyası eklenebilir; çalıştırmayı masaüstü uygulaması yapar (cihaz yalnız launch olayı gönderir). Windows: `.ps1` → `powershell -NoProfile -ExecutionPolicy Bypass -File` ("Arka planda aç" ile gizli pencere), `.bat` / `.cmd` → `cmd start` (klasörü çalışma dizini), `.vbs` → `wscript`. macOS: `.sh` / `.bash` → bash, `.zsh` → zsh, `.py` → `/usr/bin/python3`, `.scpt` / `.applescript` → osascript, hepsi Terminal açmadan; `.command` Finder gibi Terminal'de açılır. Klavye yedeğinde Windows komut dosyası Çalıştır kutusuna tam yolla yazılır.

## 2026-10-07 — Pil seviyesi kablodayken de gerçek (firmware 1.8.3)
- Sorun: kabloda şarj devresi pil ucundaki gerilimi yükseltiyor (şarj akımı × iç direnç, sonra 4,2 V sabit), ölçüm >4,25 V olunca seviye doğrudan %100 yazılıyordu.
- Pilde: filtrelenmiş gerilim doğrusal değil Li-Po deşarj eğrisiyle yüzdeye çevrilir (3,30 V = %0, 4,16 V = %100); düşüşler yumuşak izlenir, kablo çıkınca 3 dk gevşeme süresince seviye yükselmez.
- Kabloda: seviye takılmadan önceki değerden başlar, şarj hızıyla artar (BAT_CHARGE_MA 500 mA / BAT_MAH 2000 mAh ≈ %25/saat, %80 üstünde yavaşlar). Üst sınır ölçülen gerilimin eğrideki karşılığı, alt sınır 0,10 V (BAT_IR_V) düşülmüş karşılığı (yalnız 4,12 V altında). %100'e varınca "şarj" biter.
- Kablo = USB host bağlı ya da gerilim >4,22 V (duvar şarjı). Seviye RTC belleğinde tutulur; güncelleme/yeniden başlatma sonrası sıfırdan tahmin edilmez. Soğuk açılış kabloda ise ilk değer gerilimden tahmin edilir.
- Durum çubuğunda "şarj" yazısı yerine yüzde + pil simgesinde şimşek.
- Şarj akımı: kartta TP4065 doğrusal şarj entegresi, programlama direnci R13 = 2 kΩ → 1000 V / 2 kΩ ≈ 500 mA (LilyGO wiki: varsayılan 500 mA; GitHub T-Display-S3 #230: en kötü durumda ≈ 520 mA). Kartta akım sensörü yok; firmware akımı ölçemez, yalnız pil gerilimini (GPIO4, ×2 bölücü) görür. Gerçek akım ısınmayla (doğrusal entegre, ~0,6 W) ve kart yükünden dolayı biraz düşük olabilir; USB-C ölçerle ya da pil kablosuna seri multimetreyle doğrulanmalı.

## 2026-10-07 — Kablo çıkınca "şarj" kalıyordu (firmware 1.8.4)
- Kartta VBUS algılama hattı yok: kablo bilgisayardan çekilince TinyUSB yalnız "suspend" verir, "mounted" bayrağı açık kalır. 1.8.3 bunu kablo sayıyordu.
- Artık kablo = USB host bağlı ve uykuda değil, ya da şarj cihazı. Şarj cihazı gerilim sıçramasından bulunur: hızlı ortalama yavaş ortalamanın 0,06 V (BAT_STEP_V) üstüne çıkınca takıldı, altına inince çekildi sayılır; USB suspend de şarj cihazı bayrağını siler. Açılışta gerilim >4,25 V ise şarj cihazıyla açıldı sayılır.
- Bilinen sınır: bilgisayar uykudayken (USB suspend) kablo takılı olsa da "şarj" görünmez, seviye pil hesabıyla devam eder.

## 2026-10-07 — Windows'ta "Cihazınızı yeniden bağlamayı deneyin" (firmware 1.8.5)
- Belirti: Windows'ta Bluetooth ayarları sürekli "yeniden bağlamayı deneyin" uyarısı veriyordu; cihaz yalnız Mac mini ile eşleşmişti.
- Neden (büyük olasılıkla): kablo Windows'a takılı değilken masaüstü uygulaması 12 sn'de bir Web Bluetooth ile cihaza bağlanıyordu. Cihaz Windows'la eşleşmemişken her bağlantı Windows'un kendi eşleştirmesini başlatıyor, bağlantı kapanınca eşleştirme yarıda kalıyor ve uyarı tekrar tekrar çıkıyordu; Ayarlar'dan elle eşleştirme de bu denemelerle çakışıyordu.
- Uygulama: Windows'ta Bluetooth ancak cihaz Windows'ta eşleşmiş görünüyorsa (Get-PnpDevice, sınıf Bluetooth, BTHLE\DEV_*, ad = cihaz adı; 60 sn önbellek) denenir; değilse kayda bir kez "Windows Ayarlar → Bluetooth ve cihazlar → Cihaz ekle" notu düşer. Başarısız denemelerden sonra bekleme 12 sn → 30 sn → 1 dk → 5 dk. Windows sorgulanamazsa engellenmez. macOS'ta değişiklik yok.
- Firmware: `{"cmd":"ble_forget"}` bütün Bluetooth eşleşmelerini siler, bağlı bilgisayarları düşürür (yalnız USB'den). hello yanıtında `bonds` (eşleşme sayısı). Ayar sayfasında Cihaz kartında "Bluetooth eşleşmelerini sil" düğmesi (USB'de, 1.8.5+).
- NimBLE en fazla 3 eşleşme tutar (CONFIG_BT_NIMBLE_MAX_BONDS 3); dördüncü bilgisayar en eskisini siler.

## 2026-10-07 — Bağlantılar sayfası: Bluetooth bilgisayarı cihazdan seçilir (firmware 1.9.0)
- Kullanıcı isteği: eşleştirme ve bilgisayar seçimi cihazdan, elle yapılsın; Bluetooth ve Wi-Fi aynı sayfada olsun (ayrı ekran yok).
- Döndürgeç listesinde yeni sayfa "Bağlantılar" (pages.connections.enabled, varsayılan açık; Ses ve parlaklık'tan sonra). Üstte Bluetooth durumu, ortada liste, altta Wi-Fi satırı.
- Liste: "Otomatik · eşleşmiş hepsi", eşleşmiş her bilgisayar (ad + "bağlı"), "Yeni cihaz eşleştir", "Eşleşmeleri sil". Bas → seçim modu, çevir → satır, bas → uygula; basılı tut veya 20 sn → çık. A: Bluetooth aç / kapat (NVS vdbt/off). B: hızlı uygulama.
- Eşleştirme yalnız eşleştirme modunda (90 sn): açılışta NimBLE bonding kapalı, modda açılır. Mod dışında eşleşmeye çalışan bilgisayar düşürülür ve cihazda "Eşleştirme kapalı" yazar. Yeni bilgisayar eşleşince mod kapanır; bir bilgisayar seçiliyse seçim yenisine geçer.
- Bilgisayar seçilince (NVS vdbt/sel, kimlik adresi) diğer bağlantılar düşürülür; diğer eşleşmiş bilgisayarlar bağlanınca şifreleme biter bitmez (kimlik adresi o an belli) düşürülür. Yayın sürer (Windows Web Bluetooth taraması için).
- Bilgisayar adı: masaüstü uygulaması Bluetooth'ta ilk companion mesajında `host` gönderir (Mac: ComputerName, Windows: COMPUTERNAME); yoksa cihaz kendi görevinde bilgisayarın GATT Device Name (0x1800/0x2A00) değerini okur; o da yoksa "Bilgisayar XXXX". NVS vdbt/n<adres>.
- Wi-Fi satırı yalnız yer tutucu ("Kapalı · yakında"): cihaz Wi-Fi kullanmıyor (PSRAM yok, ~50–70 KB RAM gerekir). Wi-Fi gelirse ağ adı ve şifre masaüstü uygulamasından USB ile gönderilecek (kullanıcı tercihi).
- hello: `btOff`.

## 2026-10-07 — Aktif bilgisayar: cihaz en son kullanılan bilgisayarı izler (firmware 1.9.1)
- Kullanıcı isteği: bilgisayarlar arası geçiş için eşleşme kaldırılmasın, hangi bilgisayar kullanılıyorsa cihaz ona gitsin.
- Masaüstü uygulaması her companion mesajında `idle` (Electron powerMonitor.getSystemIdleTime, saniye) gönderir; ilk (ack) mesajda `host` (bilgisayar adı) USB'de de gider.
- Cihaz bilgisayar başına (USB = 0xFFFE, Bluetooth = bağlantı tutamacı) son mesaj ve son kullanıcı girişi zamanını tutar; 6 sn mesaj gelmeyen, USB'si askıda olan ya da Bluetooth'u kopan düşer. En son girişi olan "aktif"tir.
- Aktif bilgisayara giden: HID tuşları ve medya tuşları (Bluetooth'ta yalnız o bağlantıya notify; önceden iki bilgisayar bağlıysa tuşlar ikisine birden gidiyordu), olaylar (launch, media, sys, input, select, status). Ekran verisi (stats, media, media_art, sys, mail) yalnız aktiften alınır; idle bildiren uygulama yoksa eski kural (USB'deki besler).
- Uygulama yoksa: tuşlar USB'ye, USB yoksa en son bağlanan Bluetooth bilgisayarına.
- Aktif değişince cihaz "Aktif: <ad>" gösterir, medya/ses verisini sıfırlayıp yeni bilgisayara status/select/media select gönderir. Bağlantılar başlığında "Aktif: <ad>", listede aktif bilgisayarın yanında "aktif"; ilk satır "Aktif bilgisayar · otomatik".

## 2026-10-08 — Asıl neden: ikinci bilgisayar eşleşince ilki siliniyordu (firmware 1.9.2)
- Windows sürekli "Cihazınızı yeniden bağlamayı deneyin" diyordu. Neden NimBLE'nin bağ deposu: Arduino-ESP32 3.3.12 sdkconfig'i CONFIG_BT_NIMBLE_MAX_CCCDS 8 ve MAX_BONDS 3 veriyor. Eşleşmiş her bilgisayar ~5 bildirim aboneliği (CCCD) saklar: HID rapor 1, rapor 2 (medya), pil, GATT service changed, Volkan Deck TX. İki bilgisayar 10 kayıt ister.
- Depo dolunca NimBLE'nin varsayılan store_status_cb'si (ble_store_util_status_rr) CCCD taşmasında "şimdiki hariç en eski eşi" eşleşmeden çıkarır. Windows eşleşip abone olurken Mac mini'nin bağı siliniyor, Mac yeniden eşleşince Windows'unki gidiyordu; Windows eski anahtarla bağlanamayınca uyarıyı veriyordu.
- Düzeltme: derlemede -DMYNEWT_VAL_BLE_STORE_MAX_CCCDS=32 -DMYNEWT_VAL_BLE_STORE_MAX_BONDS=4 (NimBLE'nin esp_nimble_cfg.h'si bu değerleri #ifndef ile alır; sdkconfig'e dokunmak gerekmez). Derlenmiş ELF'te ble_store_config_cccds 512 bayt (32 × 16), peer_secs 352 bayt (4 × 88). `tools/build_firmware.sh` bayrakları verir; Hid.h bayraksız derlemede #error verir.
- Ek güvenlik: kendi onStoreStatus'umuz CCCD taşmasında başka bilgisayarı silmez, yalnız o kaydı saklamaz (BLE_HS_ESTORE_CAP). Bağ taşması (5. bilgisayar) en eskiyi silmeye devam eder.
- Güncellemeden sonra cihazdaki ve bilgisayarlardaki eski eşleşmeler bir kez temizlenip yeniden eşleştirilmeli (eski sürümde biri zaten silinmiş olabilir).

## 2026-10-08 — "Eşleşmeleri sil" eşleşmeleri silmiyordu (firmware 1.9.3)
- NimBLE ble_gap_unpair: eş kimlik anahtarı (IRK) dağıtmışsa ve yayın ya da tarama sürüyorsa BLE_HS_EBUSY döner, hiçbir şey silmez. Mac ve Windows her zaman IRK gönderir; cihaz da hep yayında olduğu için deleteAllBonds ilk eşte başarısız oluyordu.
- bleForget artık: eşleştirme modunu kapatır, bt.hold ile yayını kilitler (bağlantı geri çağrıları yeniden başlatamaz, gelen bağlantı düşürülür), bağlantıları kapatıp en çok 1,5 sn bekler, deleteAllBonds çalıştırır; eşleşme kalırsa ble_store_clear ile depoyu tamamen siler. Sonucu döndürür: cihaz "Eşleşmeler silindi" ya da "Silinemedi" gösterir, ble_forget komutu ok / "busy" yanıtlar.

## 2026-10-08 — Menü: sayfalar döndürgeç listesinden çıktı; web sitesi kısayolu (firmware 1.9.4)
- Kullanıcı isteği: uygulamalara ulaşmak için fazla adım vardı; Medya, Ses ve parlaklık ve Bağlantılar yalnız seçilince açılan sayfalar olsun.
- Döndürgeç listesi: Ana sayfa, Kartlar, uygulamalar, en sonda "Menü" (en az bir sayfa açıksa). Liste başa sardığı için Menü ana sayfadan bir tık geride.
- Menü ekranı açık sayfaları listeler; her biri bir tuşla açılır: 3 sayfa → A / bas / B, 2 → A / B, 1 → bas. Eşleşmeyen A / B hızlı uygulamasını açar.
- Açılan sayfa (subPage) eskisi gibi çalışır (curKind sayfanın türünü döndürür); çevirince listede komşuya geçilir ve sayfa kapanır; basılı tutma, sayfanın kendi işi yoksa Menü listesine döner (Medya'da basılı tutma ses modu olarak kaldı). Müzik uygulaması açılınca Medya yine kendiliğinden açılır. select olayı açık sayfanın kimliğini (media / system / connections) gönderir.
- Ayar sayfası: Menü önizlemesi ve düzenleyicisi; sayfa düzenleyicilerinde "Menüde göster".
- Uygulama listesinde "Web sitesi ekle": adres (https'siz de yazılabilir; yalnız http/https kabul edilir) ve isteğe bağlı ad. Uygulama "Çalıştır" yöntemiyle adresi açar (masaüstü uygulaması varsayılan tarayıcıda; yoksa Win+R). Ad alan adından gelir; ikon Google favicon hizmetinden, internet yoksa küre.

## 2026-10-08 — Menü seçimi döndürgeçle; Menü yalnız ana sayfadan sola (firmware 1.9.5)
- A / bas / B kısayolları kaldırıldı (sayfa eklendikçe ölçeklenmiyordu). Menü'de bas → imleç (son açılan sayfada), çevir → seç, bas → aç; basılı tut ya da 15 sn → seçimden çık. Liste kaydırılır (3 satır görünür), ileride eklenen sayfalar sığar. A / B Menü'de de hızlı uygulamalarını açar.
- Açık sayfadan basılı tutunca (sayfanın kendi işi yoksa) Menü listesine imleç o sayfadayken dönülür.
- Döndürgeç adımı (wheelStep): Menü listenin sonunda durur ama yalnız ilk öğede (ana sayfa) sola çevirince gelir. Son uygulamadan sağa → ana sayfa (sarma kapalıysa durur); Menü'den sağa → ana sayfa, sola → son uygulama. Ayar sayfası önizlemesi aynı kuralı kullanır.

## 2026-10-08 — A / B'ye Menü sayfaları atanabilir (firmware 1.9.6)
- quick.a / quick.b bir uygulama kimliği ya da "__media", "__system", "__connections" olabilir. Cihaz sayfa kimliğinde Menü'deki sayfayı doğrudan açar (sayfa kapalıysa "… ekranı kapalı"). Ana sayfada ve uygulama görünümünde A / B satırı sayfanın simgesini ve adını gösterir.
- Sayfaların kendi A / B işi sürer: Medya'da önceki / sonraki, Ses ve parlaklık'ta sessiz / mikrofon, Bağlantılar'da A Bluetooth aç / kapat.
- Ayar sayfası: Buton A / B düzenleyicisinde önce üç ekran, sonra uygulamalar; cihaza giden yapılandırma ve fark listesi sayfa kimliklerini korur.
- Ayar sayfasının bütün betiklerini derleyen test eklendi (page-syntax.test.js): fazladan bir parantez sayfayı açılışta bozmuştu, işlev testleri yakalamamıştı.

## 2026-10-08 — Wi-Fi (isteğe bağlı), basılı tutma her yerde ana sayfa, Menü'de sola kalma (firmware 1.10.0)
- Wi-Fi: kullanıcı isteğiyle eklendi; önceki "cihaz Wi-Fi kullanmaz" kuralı değişti (AGENTS.md). 1.11.0'da yeniden kaldırıldı (aşağıda). Ağ adı ve şifre ayar sayfasındaki Cihaz ayarları → Wi-Fi kartından gönderilir (wifi_scan, wifi_set, wifi_status, wifi_on, wifi_forget). Şifre yalnız cihazda (NVS vdwifi) durur, hiçbir yanıtta geri gönderilmez; uygulama saklamaz. Şifre boş (açık ağ) ya da 8–63 karakter.
- Ağ kaydedilmedikçe radyo kapalı. Bağlanınca NTP (pool.ntp.org, time.google.com) saati verir; masaüstü uygulaması 6 saattir saat göndermediyse cihaz saati NTP'den alır. Yerel saat farkı uygulamanın son "time.tz" değerinden saklanır (varsayılan +3 saat).
- Bluetooth ile birlikte çalışmak için modem uyku açık kalır (WiFi.setSleep(true); kapatılırsa ESP-IDF çöker). Bağlanamazsa 20 sn sonra "Bağlanamadı", dakikada bir yeniden dener.
- Bellek: Wi-Fi kütüphanesi bağlanınca statik RAM 75,3 KB'tan 96,0 KB'a çıktı (+20,7 KB, Wi-Fi kapalıyken de); radyo açıkken yığın yaklaşık 50 KB daha kullanır. 1.8.x'teki "Cihaza yaz" paniği bellek kaynaklıydı; hello'daki heap / block izlenmeli.
- Cihazda Bağlantılar sayfasının alt satırı Wi-Fi durumunu gösterir (ağ, sinyal, bağlanıyor / bağlanamadı); B tuşu Wi-Fi'yi açar / kapatır (ağ kayıtlıysa).
- Döndürgeci basılı tutmak her ekranda ana sayfaya döner; açık modlar kapanır (ses ayarı, Bağlantılar ve Menü imleci). Eşleştirme modu arka planda süresini doldurur.
- Medya: A basılı → sessiz aç / kapat, B basılı → ses modu (çevirerek ses; tekrar B basılı ya da 6 sn ile biter). Kısa A / B önceki / sonraki. Diğer ekranlarda A / B'yi basılı tutmak kısa basma gibi çalışır.
- Ses ve parlaklık: ayar modundan çıkış artık basılı tutma değil; mod 6 sn sonra kendisi kapanır, basılı tutma ana sayfaya götürür. Bağlantılar ve Menü'de imleç basılı tutmayla kapanmak yerine ana sayfaya dönülür.
- Menü'de sola çevirmek Menü'de bırakır (son uygulamaya geçmez). Menüden açılan bir ekranda sola çevirmek Menü listesine döndürür; sağa çevirmek ana sayfaya.

## 2026-10-08 — Wi-Fi ağları kendiliğinden listelenir (firmware 1.10.1)
- Sorun: Wi-Fi kartı düğmeleri çizildiği anki bağlantı durumuna göre kapatıyordu; sayfa cihaz bağlanmadan çizildiyse "Ağları tara" kapalı kalıyordu. Ağ adı da elle yazılıyordu.
- Kart cihazı bekler (1,5 sn'de bir); cihaz bağlı ve firmware ≥ 1.10.0 olunca, Cihaz ayarları sekmesi açıksa ağları kendisi tarar. Liste sinyale göre sıralı; ağa tıklayınca altında şifre alanı ve Bağlan açılır (açık ağda şifre yok). Elle ağ adı alanı kaldırıldı. Eski firmware'de "Firmware yükle" düğmesi çıkar.
- Tarama sonucu ve açık ağ yeniden çizimlerde korunur; en çok dakikada bir tarama (sayfa her düzenlemede yeniden çiziliyor, cihaz taramada 2–4 sn meşgul).
- Cihaz Wi-Fi'yi başlatamazsa (bellek) wifi_scan "scan_failed" ve heap döner; sayfa bunu "Cihaz Wi-Fi'yi başlatamadı" diye gösterir.

## 2026-10-08 — Wi-Fi kaldırıldı, saat Wi-Fi'siz korunur, ek bellek teşhisi (firmware 1.11.0)
- Kullanıcı Wi-Fi'yi deneyemedi: tarama "bellek yetmedi" ile başlamadı. Karar (kullanıcı): Wi-Fi tamamen kaldırıldı. Wifi.h, wifi_* komutları, ayar sayfasındaki Wi-Fi kartı ve Bağlantılar'daki Wi-Fi satırı silindi; Bağlantılar listesi bir satır büyüdü (6 satır). Statik RAM 96,0 KB → 75,3 KB.
- 1.10.x'te cihaza kaydedilmiş ağ adı ve şifre (NVS vdwifi) açılışta silinir.
- Saat: uygulamadan gelen her "time" çipin kendi saatini de ayarlar (settimeofday). Bu saat yeniden başlatma, çökme ve derin uykuda ("Kapanıyor") sürer; uygulama bağlanmadan da saat ve otomatik tema doğru açılır. Saat dilimi değişince NVS vdclk/tz'ye yazılır (varsayılan +3 saat). Yalnız pil tamamen biterse uygulama bağlanana kadar saat yok. Derin uykuda çipin iç RC saati kullanıldığından uzun uykudan sonra birkaç dakika kayabilir; uygulama bağlanınca düzelir.
- Ek bellek teşhisi: hello'da embPsram (çip paketinde PSRAM var mı, esp_chip_info CHIP_FEATURE_EMB_PSRAM), psramInit (esp_psram_is_initialized), chipRev, flashMB. Ayar sayfası Cihaz özetinde "Bellek" çipi ve bağlantı kaydında teşhis satırı. Çipte PSRAM var ama başlamıyorsa yazılım tarafı, yoksa kart PSRAM'sız bir sürüm.

## 2026-10-08 — Ek bellek (PSRAM): çipe uygun yazılım, ek bellek yokken ikon önbelleği, Bellek kartı (firmware 1.12.0)
- Derleme OPI (qio_opi, CONFIG_SPIRAM_MODE_OCT) için doğruydu ve esp_psram_init firmware'de vardı; yine de kart 0 MB bildiriyordu. OPI yazılımı 2 MB'lık quad (QSPI) ek belleği başlatamaz (klon kartlarda ESP32-S3R2 olabilir), QSPI yazılımı da octal belleği başlatamaz.
- Artık iki derleme var: firmware/bin (OPI) ve firmware/bin-qspi (QSPI; Arduino psramInit ile çalışma anında arar, bulamazsa ek belleksiz devam eder). tools/build_firmware.sh ikisini de derler (build.psram_type=opi / qspi). embed_firmware.py FIRMWARE.parts (OPI) ve FIRMWARE.qspi'yi gömer (app/index.html ~3,8 MB).
- "Firmware yükle" esptool-js ile çipin eFuse PSRAM_CAP alanını okur: 1 = 8 MB OPI → OPI, 2 = 2 MB QSPI → QSPI, 0 = yok → QSPI (harici quad bellek varsa onu da bulur); okunamazsa OPI (LilyGO kartı). Seçim yükleme kaydına yazılır.
- hello: psramCap, psramVendor (eFuse), fwPsram ("opi" / "qspi"), embPsram, psramInit, heap, block.
- Ek bellek yokken uygulama ikonları artık açılışta RAM'e yüklenmez (16 uygulama ≈ 51 KB). 6 yuvalı önbellek (≈ 19 KB) ekrandaki ikonları /icons/<id>.bin'den çizilirken yükler, en eski çizileni çıkarır; applyConfig önbelleği de boşaltır. Ek bellek varsa ikonlar eskisi gibi ek bellekte.
- Ayar sayfası Cihaz ayarları → "Bellek" kartı: ek bellek durumu, çipteki ek bellek, yüklü yazılım tipi, boş iç bellek ve en büyük parça (çubuk), duruma göre açıklama; yazılım çipe uymuyorsa "Uygun yazılımı yükle". Her status olayında (5 sn) güncellenir; "Yenile" hello'yu yeniden okur.

## 2026-10-08 — Ek bellek gerçekten açıldı: BOARD_HAS_PSRAM (firmware 1.12.1)
- Asıl neden: `lilygo_t_display_s3` kart tanımı `BOARD_HAS_PSRAM` vermiyor. Arduino-ESP32 3.x `esp32-hal-psram.h` içinde bu tanım yoksa `CONFIG_SPIRAM`'i siliyor; `psramFound()` hep false, `ps_malloc` / `ps_realloc` hep NULL, `ESP.getPsramSize()` hep 0 oluyordu. ESP-IDF ise ek belleği açılışta başlatıp yığına ekliyordu (1.11.1'in ara derlemesi `heap_caps_get_total_size(MALLOC_CAP_SPIRAM)` ile 8192 KB okudu): 4 KB'tan büyük sıradan malloc'lar zaten ek bellekteydi, ama ekran tamponu, animasyon, ikonlar ve satır tamponları iç RAM'de kalıyordu.
- Donanım (esptool, 2026-10-08, Sencer'in kartı): ESP32-S3 (QFN56) rev v0.2, `Embedded PSRAM 8MB (AP_3v3)`, eFuse PSRAM_CAP = 1 (8M), PSRAM_VENDOR = 1 (AP_3v3), flash 16 MB 3.3 V. 1.12.0'ın "QSPI klon kart" varsayımı bu kart için geçerli değil; QSPI derlemesi de aynı `BOARD_HAS_PSRAM` eksikliğiyle derlendiği için çözmüyordu. QSPI derlemesi ve çipe göre seçim kaldırıldı, tek (OPI) derleme.
- 1.11.0'ın `embPsram`'ı yanlıştı: ESP-IDF'nin S3 `esp_chip_info()`'su `CHIP_FEATURE_EMB_PSRAM`'i hiç doldurmaz. Artık eFuse PSRAM_CAP'ten okunuyor (hello: psramCap, psramVendor, embPsram = cap != 0).
- Derleme: `tools/build_firmware.sh` `-DBOARD_HAS_PSRAM` verir; `Board.h` bu tanım yoksa derlemeyi durdurur. arduino-cli çekirdek önbelleğini (`core.a`) derleme bayraklarına bakmadan anahtarlıyor; 5 Ekim'den kalan bayraksız `core.a` yeniden kullanılıyordu. Betik `ARDUINO_BUILD_CACHE_PATH`'i bayrakların özetine göre ayırır (`firmware/VolkanDeck/build/cache-<özet>`). Derlenmiş ELF'te `psramFound` / `ps_malloc` 7 baytlık boş gövdeyse PSRAM katmanı yine kapalıdır.
- `psramFound()`'a güvenilmez: `CONFIG_SPIRAM_BOOT_INIT` ile Arduino, açılış başarısız olsa da true döndürür. Firmware `psramOk()` (yığında SPIRAM var mı) kullanır; satır tamponu ek bellek alamazsa iç RAM'e döner (ara derlemede `ps_realloc` NULL döndüğü için seri okuma görevi ilk tamponu sonsuza kadar bekledi, kart komut almadı).
- Ekran tamponu (320×170×2 = 108 KB) önce iç RAM'e konur (panele aktarım ek bellekten daha yavaş); sığmazsa ek belleğe. Animasyon kareleri, ikonlar, kapak, satır ve gönderme tamponları ek bellekte.
- Kartta ölçülen (1.12.1, USB): psram 8192 KB, boş iç RAM 35 → 58 KB, 55 karelik GIF ek bellekte (en büyük boş blok 6271 KB). Cihaza yaz ve Bluetooth çalıştı; GIF kullanıcıya göre biraz daha akıcı (ölçülmedi).
- 1.12.0'dan kalanlar: ek bellek yokken 6 yuvalı ikon önbelleği (artık `psramOk()` ile), ayar sayfasındaki Bellek kartı (QSPI / yazılım tipi satırları çıkarıldı; 1.12.1'den eski firmware'de "Firmware'i güncelle").

## 2026-10-08 — Wi-Fi geri geldi, yalnız uygulamadan (firmware 1.13.0) ve uygulamanın adı Game Deck
- Ek bellek 1.12.1'de açıldığı için 1.10.x'teki Wi-Fi geri alındı (`Wifi.h`). Ağ yalnız ayar sayfasındaki Cihaz ayarları → Wi-Fi kartından seçilir: kart cihaz hazır olunca ağları kendisi tarar (dakikada en çok bir kez), ağa dokununca şifre alanı açılır, "Bağlan" `wifi_set` gönderir. Aç/Kapat (`wifi_on`) ve "Ağı unut" (`wifi_forget`) aynı kartta. Cihazda ayar yok; Bağlantılar sayfasındaki WI-FI satırı yalnız durumu gösterir.
- Şifre yalnız cihazın NVS'inde (`vdwifi`) durur; `wifi_status` / `hello` geri göndermez, uygulama kaydetmez. `wifi_set`: SSID ≤ 32, şifre boş veya 8–63 karakter.
- Bellek: Wi-Fi kütüphanesi sabit iç RAM'i ~20 KB artırır (derlemede 75 → 96 KB). Wi-Fi istenince (açık + ağ kayıtlı) 108 KB'lık ekran tamponu açılışta ek belleğe konur; radyo açılırken iç RAM yetmezse tampon ek belleğe taşınır (`wifiMakeRoom`). Boş iç RAM 45 KB altındaysa radyo açılmaz, durum `nomem` ("Bellek yetmedi"). Modem uykusu açık kalır.
- Saat: bağlıyken NTP (`pool.ntp.org`, `time.google.com`); uygulamanın gönderdiği saat ve saat dilimi yine geçerli. 1.11.0'ın açılışta `vdwifi`'yi silmesi kaldırıldı.
- Uygulamanın görünen adı **Game Deck** (pencere, tepsi, bildirimler, ayar sayfası, kurulum betikleri, cihazın USB ürün adı ve varsayılan Bluetooth adı). Ayarlar kaybolmasın diye `userData` eski "Volkan Deck" klasöründe sabit. Kurulum betikleri `Game Deck.app` / `%LOCALAPPDATA%\Programs\Game Deck` kurar, eski Volkan Deck kurulumunu ve kısayollarını kaldırır. Değişmeyenler: depo adı, `firmware/VolkanDeck`, paket adı `volkan-deck`, bundle id `com.volkan.deck`, macOS imza kimliği "Volkan Deck Yerel" (değişirse izinler yeniden sorulur). Cihazda kayıtlı Bluetooth adı kendiliğinden değişmez.

## 2026-10-08 — Ana ekranda Bluetooth ve Wi-Fi simgeleri (firmware 1.13.1)
- Ana ekranın durum satırında, sayfa sayacı ile bağlantı yazısı (usb / ble) arasında iki küçük simge.
- Bluetooth: bilgisayar bağlıysa mavi + yeşil nokta; açık ama bağlı değilse gri; eşleştirme modunda turuncu; kapalıysa (veya "Sadece USB") gri ve üstü çizili.
- Wi-Fi: bağlıyken beyaz, sinyal gücü 1–3 çizgi (-60 / -72 dBm eşikleri, Bağlantılar sayfasıyla aynı); bağlanırken turuncu; bağlanamadı / bellek yetmedi kırmızı çizili; kapalı veya ağ seçilmemişse gri çizili.
- Durum her 500 ms'de kontrol edilir; değişirse ana ekran yeniden çizilir (tasarruf modunda da).

## 2026-10-08 — Bağlantı yazısı yerine simge (firmware 1.13.2)
- Durum satırındaki "usb" / "ble" / "none" yazısı kaldırıldı. Yerine USB ile bağlıyken beyaz USB simgesi, Bluetooth ile bağlıyken mavi Bluetooth simgesi, bağlı değilken gri ve üstü çizili USB simgesi.
- Ana ekranda Bluetooth durum simgesi zaten olduğu için Bluetooth bağlantısında ayrıca simge çizilmez; USB ve "bağlı değil" simgesi yine görünür.

## 2026-10-08 — iOS tarzı pil göstergesi (firmware 1.13.3)
- Durum satırındaki pil kutusu ve dışındaki "%" yazısı yerine iOS tarzı kapsül: yuvarlak köşeli gövde (soluk iz), seviye kadar dolu, yüzde sayısı gövdenin içinde (dolu kısımda oyuk, boş kısımda açık renk), ayrı küçük kutup başı (tam dolunca seviye renginde).
- Renkler: normal beyaz (açık temada koyu), %20 altında kırmızı, şarj olurken yeşil ve kapsülün solunda yeşil şimşek.
- Kapsül x 284–313, kutup başı 314–316. USB / Bluetooth simgesi 262'ye, ana ekrandaki BT / Wi-Fi simgeleri bir sola kaydı.

## 2026-10-08 — Piksel simgeler; Medya ve Ses ve parlaklıkta döndürgeç sayfanın içinde (firmware 1.13.4)
- Durum satırındaki Bluetooth ve USB simgeleri kenar yumuşatmalı çizgilerden (1.13.2) piksel bitmap'e geçti: 1 px çizgi, yalnız 45° köşegen, yumuşatma yok (`BM_BT` 7×13, `BM_USB` 15×9, `drawBm`). Küçük panelde bulanık görünüyorlardı. "Bağlı değil" çizgisi de pikselli (`pxSlash`). Wi-Fi ve pil olduğu gibi kaldı. Bağlantılar sayfasındaki ve menüdeki büyük Bluetooth simgesi değişmedi.
- Medya ve Ses ve parlaklık sayfalarında döndürgeç artık sayfadan çıkmaz: Medya'da çevirince doğrudan ses değişir; Ses ve parlaklık'ta çevirince seçili değer değişir (başta ses, basınca ses ↔ parlaklık). Çıkmak için uzun basılır (ana sayfa) veya ana sayfaya dönüş süresi beklenir. Medya'da "Ana sayfaya dönme" açıksa (varsayılan) beklemekle dönülmez.
- Medya'da B basılı tutma (ses modu) kaldırıldı; B basılı = B (sonraki şarkı). A basılı = sessiz, aynı kaldı.
- Ayar sayfasındaki önizleme ve kontrol listesi aynı davranışa ve aynı durum satırına güncellendi.

## 2026-10-08 — Bağlantılar'da da döndürgeç sayfanın içinde (firmware 1.13.5)
- Bağlantılar sayfasında döndürgeç çevrilince satır imleci hemen açılır (aktif satırdan başlar) ve satırlar arasında gezer; sayfadan çıkmaz, sola çevirmek de menüye dönmez. Basınca seçili satır uygulanır (bilgisayar seç, yeni cihaz, eşleşmeleri sil). Çıkış: uzun bas veya bekle. Bluetooth kapalıyken / eşleştirme sırasında çevirmek bir şey yapmaz.
- Üst satır ipucu "çevir: seç · A: kapat". Ayar sayfasındaki önizleme ve kontrol listesi güncellendi.

## 2026-10-08 — Wi-Fi taraması arka planda (firmware 1.13.6)
- Belirti: uygulama açılınca ya da ⌘R ile yenilenince kart birkaç saniye donuyor, uygulama bağlantıyı yeniden kuruyordu (Bağlantılar sayfasından bağımsız). Neden: Cihaz ayarları → Wi-Fi kartı her açılışta `wifi_scan` gönderiyor, firmware `WiFi.scanNetworks(false)` ile beklemeli tarıyordu. Bluetooth anteni paylaştığı için tarama kartta 8,9 sn sürdü; bu sürede ana döngü (ekran, komutlar) duruyordu.
- Firmware: `wifiScanStart()` taramayı `scanNetworks(true)` ile başlatır; `protoPoll` başındaki `scanPoll()` bitince cevabı isteğin geldiği yoldan (USB / Bluetooth bağlantısı) gönderir; 12 sn'de bitmezse iptal. Tarama sürerken ikinci `wifi_scan` → `busy`. Ölçüm: tarama sürerken `wifi_status` 33 kez ≤ 55 ms'de cevaplandı.
- Ayar sayfası: Wi-Fi zaten bağlıysa açılışta tarama yok; "Yeniden tara" düğmesi tarar.
- `Wifi.h` → `WifiLink.h`: büyük/küçük harf ayırmayan diskte (macOS, Windows) `#include <WiFi.h>` taslak klasöründeki `Wifi.h`'ı buluyordu; temiz derleme hata veriyordu (eski `includes.cache` ile çalışıyordu).


## 2026-10-08 — Başkasının deck'ine Bluetooth ile bağlanma denemesi (uygulama)
- Belirti: Sencer'in deck'i kendi Mac'ine USB ile bağlıyken, aynı odadaki Volkan'ın Mac'inde belirli aralıklarla "Sencer Deck'e bağlanılsın mı?" penceresi çıkıyordu; cihaz eşleştirme modunda değildi.
- Neden: kabloyla bağlı olmayan bilgisayarda uygulama Bluetooth veri kanalını 12 sn / 30 sn / 1 dk, sonra 5 dk aralıkla dener. Seçici yalnız servis UUID'sine bakıp `list[0]`'ı alıyordu, yani menzildeki herhangi bir Game Deck'i. "Bu bilgisayar cihazla eşleşmiş mi?" kapısı yalnız Windows'taydı (`blePaired`, 1.8.5); macOS'ta hep `true` döndüğü için eşleşmemiş deck'e bağlanılmaya çalışılıyor, macOS da deck'in sahibi olmayan Mac'te eşleştirme penceresi açıyordu. Cihaz ayrıca eşleştirme modunda olmasa da hep bağlantıya açık reklam yayınlar (bağlı bilgisayarlar ve masaüstü uygulaması bulabilsin diye); bu değişmedi, firmware'e dokunulmadı.
- Çözüm (yalnız `app/`): `app/ble-pick.js`. macOS'ta `blePaired` `system_profiler SPBluetoothDataType -json` ile bu Mac'in eşleşmiş cihazlarına bakar; ayarlardaki cihaz adı yoksa Bluetooth hiç denenmez (Windows'taki gibi, sorulamazsa engellenmez). Seçici artık `list[0]` değil, ayarlardaki adı taşıyan cihazı seçer; ad uyuşan yoksa 8 sn sonra vazgeçer.
- Sınır: kapı cihaz adına dayanır (Windows'taki gibi). İki deck aynı adı taşırsa ve bu bilgisayar birine eşleşmişse ayırt edilemez; kullanıcı deck adlarını farklı vermeli.
- Güncelleme gelene kadar çözüm yolu: Ayarlar → Cihaz → Bağlantı = "USB" (`device.connection:"usb"`) uygulamanın Bluetooth denemesini kapatır.

## 2026-10-09 — Karartılmış ekranda ilk dokunuş da çalışır (firmware 1.13.7)
- Ekran karartılmış ya da güç tuşuyla kapatılmışken döndürgeç veya bir tuş eskiden yalnız ekranı uyandırıyor, işlem ikinci dokunuşta yapılıyordu. Artık ekran uyanır ve aynı dokunuş hemen uygulanır (`wakeUp()` girdiyi yutmaz). Güç tuşu aynı kaldı: kısa bas ekranı açar / kapatır, uzun bas kapatır.

## 2026-10-09 — Şarj aletinde Bluetooth devrede kalır (firmware 1.13.8)
- Otomatik bağlantıda USB, kablonun ucunda bilgisayar olduğu bilinince önceliklidir: masaüstü uygulaması (veya ayar sayfası) USB seri üzerinden bir satır gönderdiyse (`usbPcSeen`) ya da bir program seri portu açtıysa (`Serial`). Şarj aleti, TV, konsol, monitör portu cihazı yalnız besler / tanır; o zaman Bluetooth bağlıysa tuşlar ve olaylar Bluetooth'tan gider. Bluetooth da yoksa USB'ye düşer (eskisi gibi).
- `usbPcSeen` her yeni USB oturumunda (STARTED) ve kablo çıkınca (STOPPED) sıfırlanır. "Sadece USB" / "Sadece Bluetooth" ayarları değişmedi.
- Sınır: uygulaması kapalı bir bilgisayara takılı kabloda da Bluetooth öne geçer (bilgisayarı başka cihazdan ayırt edecek sinyal yok); uygulama açılınca USB'ye döner.

## 2026-10-09 — Döndürgeç listenin sonunda durur (firmware 1.13.9)
- Sağa çevirirken son uygulamaya gelince liste orada durur; ana sayfaya atlamaz. Sola: ana sayfada menü açılır (menü varsa), menüde kalır. "Listenin sonundan başa dön" ayarı kaldırıldı (yapılandırmadaki `wrap` alanı geriye uyumluluk için duruyor, kullanılmıyor). Ana sayfaya dönmek için uzun bas veya bekle.

## 2026-10-10 — A / B'ye mikrofon ve ses kapatma (firmware 1.14.0)
- Hızlı tuş kimliklerine `__mic` (mikrofonu kapat / aç) ve `__mute` (bilgisayarın ses çıkışını, kulaklık / hoparlör, kapat / aç) eklendi. Uygulama ve menü ekranı seçimlerinin yanında Buton A / B düzenleyicisinde seçilir.
- Mikrofon yalnız masaüstü uygulamasıyla çalışır (klavyede standart tuşu yok); ses kapatma uygulama yoksa sessiz medya tuşunu gönderir. Basınca kısa bildirim çıkar ("Mikrofon kapalı / açık", "Ses kapalı / açık").
- Ana ekranda ve uygulama ekranlarında A / B satırı küçük mikrofon / hoparlör rozeti gösterir; kapalıyken rozet ve yazı kırmızı ("Mikrofon kapalı", "Ses kapalı"). Medya ve Ses ve parlaklık sayfalarında A / B o sayfanın kendi işini yapmaya devam eder.

## 2026-10-10 — Yuvarlak, arka planı görünmeyen uygulama ikonları (firmware 1.14.1)
- Sorun: ayar sayfası program ikonlarını koyu #1E232C kareye oturtup gönderiyordu; açık temada her ikonun arkasında koyu kare görünüyordu.
- Ayar sayfası artık ikonun saydam piksellerini tam #1E232C (RGB565 0x1905) yapar, yarı saydam kenarları koyuya karıştırmaz (alfa ≥ 128 opak, altı saydam). Gerçek bir piksel aynı renge düşerse bir adım kaydırılır. Biçim değişmedi: eski firmware aynı görüntüyü gösterir.
- Firmware 0x1905 ve 0xF81F piksellerini çizmez, ikonu 40 px karenin içinde 16,4 px yarıçaplı daireye keser (kare ve yuvarlak köşeli ikonlar da daire olur) ve dış halkayı balon rengine yumuşatır. Böylece ikon her iki temada temanın kendi balon rengi üzerinde durur. Ana ekrandaki 14 px küçük ikon da yuvarlak ve saydam köşeli.
- Ayar sayfasındaki önizleme ve uygulama listesi ikonları da yuvarlak (listede bütün ikonlar daire).
- Cihazdaki ikonlar "Cihaza yaz" ile yeniden gönderilir; eski ikonlarda saydam bölgeler zaten 0x1905 olduğu için güncellemeden sonra kareler hemen kaybolur, yalnız kenarda ince koyu çizgi kalabilir (bir kez Cihaza yaz ile düzelir).

## 2026-10-10 — İkon balonun içini doldurur (firmware 1.14.2)
- 1.14.1'de ikon 40 px karenin içinde 16,4 px yarıçapla kesiliyor, büyük balonda (66 px) küçük ve kırpılmış kalıyordu. Artık ikon renkli halkanın içini tamamen doldurur: büyük balonda 62 px, yandaki balonlarda 38 px çapında daire; 40 px kaynak çift doğrusal (bilinear) büyütülür, kenar yumuşak, halka ikonun kenarını örter. Ana ekrandaki 14 px ikon da daireyi doldurur.
- Ayar sayfası ikonu göndermeden önce saydam kenar boşluğunu kırpar (alfa ≥ 128 piksellerin kutusu, kare, ortalanmış), böylece çizim balonu doldurur. Önizleme de aynı kırpmayı ve dolguyu kullanır.
- Biçim aynı (40×40 RGB565). Kenar kırpması için "Cihaza yaz" ile ikonlar bir kez yeniden gönderilmeli; göndermeden de ikonlar büyür ama kenar boşluğu kalır.
- Bedel: 40 px'ten 62 px'e büyütme biraz yumuşak görünür; daha keskin olması için ikon çözünürlüğü (biçim) ileride artırılabilir.

## 2026-10-10 — Kare ikonlar da tam daire (ayar sayfası, firmware değişmedi)
- Cihaz 40 px ikonun iç teğet dairesini halkanın içine çizer (1.14.2); ikonun bu daireyi kaplaması gerekir. Ayar sayfası ikonu gönderirken (ve önizlemede) artık: 1) saydam kenar boşluğunu kırpar; 2) kare, yuvarlak köşeli kare, macOS tarzı ikonu dairenin %98,5'ini kaplayana kadar en çok 1,3 kat yakınlaştırır (köşeler zaten görünmez); 3) bu yetmiyorsa (arka planı olmayan logo) ikonu uygulamanın rengiyle dolu bir dairenin üstüne %70 boyutla koyar; renk logoya çok yakınsa koyu (#2A2F38) ya da açık (#F2F3F5) zemin seçilir.
- Uygulama listesindeki ikonlar da bu sonucu gösterir. Cihaza "Cihaza yaz" ile gider.

## 2026-10-10 — 64 px ikonlar: cihaz önizlemeyle aynı (firmware 1.15.0)
- Sorun: önizleme ikonu yüksek çözünürlüklü kaynaktan çiziyordu, cihaz ise 40×40 veriyi 62 px'e büyütüyordu; cihazdaki ikon önizlemeden belirgin biçimde bulanık ve farklıydı.
- İkon biçimi 64×64 RGB565 (8192 bayt) oldu; büyük balonda (62 px) neredeyse 1:1 çizilir. `icon_set` 64 veya 40 kabul eder (boyuttan anlaşılır: 8192 / 3200 bayt), `/icons/<id>.bin` dosya boyutuyla okunur, `App.pixN` kenarı tutar. Eski 40 px ikonlar çalışmaya devam eder.
- Ayar sayfası cihaz 1.15.0 veya yeniyse 64 px, değilse 40 px gönderir. Yeni eklenen ikonlar 128 px saklanır (önce 80 px). Önizleme cihaza giden aynı 64 px pikselleri kullanır; cihazın çizimi tarayıcıda taklit edilerek önizlemeyle karşılaştırıldı.
- Bellek: PSRAM'de ikon başına 8 KB (16 uygulama 128 KB); PSRAM yoksa ekrandaki 6 ikon iç RAM'de (en çok 48 KB). Komut satırı tamponu 128 KB, ikon satırı ~11 KB.
- Cihazdaki ikonların keskinleşmesi için firmware yüklendikten sonra "Cihaza yaz" gerekir (ikonlar 64 px yeniden gönderilir).

## 2026-10-10 — Cihaz yeniden başlayınca uygulama Bluetooth'a kendisi döner (uygulama, firmware değişmedi)
- Sorun: cihaz yeniden başlatılınca / kapatılıp açılınca masaüstü uygulaması Bluetooth'a dönmüyordu, uygulamayı kapatıp açmak gerekiyordu.
- Nedenler: 1) `send()` yanıt süresini yazma bittikten sonra başlatıyordu; yeniden başlayan cihaza Bluetooth yazması asılı kalınca `connect()` ve otomatik bağlanma döngüsü (`connecting`) sonsuza kadar bekliyordu. 2) `openBlePort` adımlarında (cihaz arama, gatt.connect, servis, bildirim, yazma) süre sınırı yoktu. 3) Yarı açık kalan bağlantı (hiçbir şey gelmiyor) hiç fark edilmiyordu; port dolu göründüğü için yeniden bağlanılmıyordu. 4) Başarısız denemeler 12 sn → 30 sn → 1 dk → 5 dk geri çekiliyordu.
- Çözüm: `send()` süresi yazmadan önce başlar; Bluetooth adımlarına süre sınırı (20/15/10/5/10 sn, yazma 6 sn) — aşılırsa bağlantı kapatılır. Bekçi: Bluetooth'ta 10 sn hiçbir satır gelmezse `hello` sorulur, yanıt yoksa bağlantı kapatılıp yeniden kurulur. Bağlantı düşünce 3 dakika boyunca 4 sn'de bir denenir (geri çekilme sıfırlanır). 60 sn'den uzun süren bağlanma denemesi sıfırlanır.

## 2026-10-11 — Ana sayfada saat, üç kart; Kartlar ekranı listeden açılıp kapanır (firmware 1.15.1)
- Ana sayfanın durum satırında sayfa numarası (ve renkli nokta) yerine saat (SS:DD) yazar; diğer ekranlarda numara kalır. Tasarruf modunda dakika değişince yalnız bu alan (x 134–211) yenilenir.
- `home.cards` 2 veya 3 kart alır. Üçüncü kart seçilince kartlar alt alta 49 / 49 / 51 px yüksekliğinde sıkışık çizilir (CPU / GPU: sıcaklık, eğri, çubuk; Ağ: indirme büyük, yükleme sağda, ping üstte; Saat, Hava, Döviz için de sıkışık düzen). Eski firmware ilk iki kartı okur.
- Ayar sayfası: Ana sayfa → Kartlar'da "Kart 3 · isteğe bağlı" (Yok / kart seçimi). Soldaki listede Kartlar satırında aç / kapat anahtarı (`pages.widgets.enabled`, "Döndürgeç listesinde göster" ile aynı ayar).

## 2026-10-12 — Saat bütün ekranlarda, sayfa numarası kaldırıldı (firmware 1.15.2)
- Durum satırının solundaki sayfa numarası ("3/12") ve renkli nokta bütün ekranlardan kaldırıldı; yerine ana sayfadaki gibi saat (SS:DD) yazar. Dakika değişince ekran yeniden çizilir; tasarruf modunda yalnız saat alanı yenilenir. Önizleme aynı.

## 2026-10-12 — Oyun içi FPS kartı, yanında ping (firmware 1.16.0, Windows)
- Kaynak: Intel PresentMon 2.6.0 konsol aracı (`PresentMon-2.6.0-x64.exe`, SHA-256 `b2a706bc…88f1af`, Intel imzalı). Kare olayları (ETW) yönetici yetkisi istediği için sensör kurulumuyla aynı tek UAC adımında kurulur: uygulama indirip SHA-256'yı doğrular; yükseltilmiş `sensor-setup.ps1` kopyayı korumalı `Program Files\VolkanDeckSensors\<SID>`'e alır, hash'i ve Intel imzasını (O=Intel Corporation) yeniden doğrular ve `VolkanDeckFPS-<SID>` görevini (SYSTEM, oturum açılışında) kurar. Kaldırma görevi, PresentMon'u ve `GameDeckFPS` ETW oturumunu da kapatır.
- `win-fps.ps1` (SYSTEM): PresentMon'u `--output_stdout --no_console_stats --no_track_gpu --no_track_input --no_track_display --exclude dwm.exe` ile çalıştırır, `MsBetweenPresents` sütunundan süreç başına son 1 sn'nin FPS'ini ve son 60 sn'nin %1 low'unu (99. yüzdelik kare süresi) hesaplar, her saniye `ProgramData\VolkanDeckSensors\<SID>\fps.json`'a yazar (yalnız son 2 sn'de kare gönderen süreçler).
- Uygulama: `win-stats.ps1` ön plandaki pencerenin süreç kimliğini de gönderir (`{nics, fg}`); `pickFps` o sürecin değerini seçer (Game Deck, Explorer ve kabuk süreçleri hariç, 4 sn'den eski veri yok sayılır). Cihaza `stats` içinde `fps: {fps, low, app}` grubu, saniyede bir.
- Cihaz: yeni kart `fps` (Ana sayfa 2 / 3 kartı ve Kartlar ekranı). Büyük FPS (<30 kırmızı, <60 turuncu), oyun adı, "1% low", sağ üstte ağ kartındaki gibi renkli ping, FPS eğrisi; sıkışık (3 kartlı) düzende FPS, oyun adı ve 1% low tek satırda. Oyun yoksa "Oyun yok", veri hiç gelmiyorsa (macOS, kurulum yok) "FPS verisi yok".
- Mevcut sensör kurulumları PresentMon içermez; Cihaz ayarlarında "Oyun FPS ölçümünü ekle" düğmesi kurulumu bir kez daha çalıştırır.

## 2026-10-12 — Sensör kurulumu "PawnIO kurulumu başarısız (183)" vermiyor
- PawnIO bilgisayarda zaten kuruluysa (önceki sensör kurulumu ya da başka program) kurucusu 183 (ERROR_ALREADY_EXISTS) döndürüyordu; betik bunu hata saydığı için "Sensör kurulumunu yenile" ve "Oyun FPS ölçümünü ekle" hep başarısız oluyordu. Artık PawnIO varsa kurucu çalıştırılmaz (sahiplik kaydı eskisi gibi), 183 de başarı sayılır.

## 2026-10-12 — FPS değeri yanıp sönmüyor
- Neden: uygulama fps.json'u SYSTEM görevi tam değiştirirken okuyunca okuma başarısız oluyor ya da dosyanın yarısını görüyordu, o saniye kartta "Oyun yok" çıkıyordu; ayrıca PresentMon'un boruya yazdığı çıktı topluca geldiği için bazı saniyelerde "son 1 sn'de kare yok" sayılıyordu.
- Uygulama: okunamayan dosyada son iyi dosya kullanılır; değer kaybolursa son değer 3 sn tutulur.
- FPS görevi (`win-fps.ps1`): FPS, satırların geliş anına göre değil en yeni karelerin kendi sürelerinden (~1 sn'lik kare süresi) hesaplanır; süreç 3 sn kare göndermezse listeden düşer. Görev korumalı kopyayı çalıştırdığı için uygulama güncellemesi ona ulaşmaz: uygulama kopyanın hash'ini karşılaştırır, eskiyse "FPS ölçümünü güncelle" düğmesi çıkar (yönetici onayı).

## 2026-10-17 — FPS kartta hiç silinmez (firmware 1.16.1)
- Uygulama (`createFpsTracker`): ön planda bir oyun bir kez değer verdiyse o oyun, süreci kapanana kadar kartta kalır. Kare gelmeyen saniye, okunamayan / eski fps.json, görevin yeniden başlaması son değeri tutar; Discord'a / masaüstüne geçilince oyun hâlâ kare gönderiyorsa onun değeri izlenmeye devam eder. Yeni bir oyun ön plana gelince o geçer; oyun kapanınca kart "Oyun yok" der.
- Cihaz: FPS verisi 15 sn'ye kadar taze sayılır (önce 5 sn), değerden hemen sonra (3 sn içinde) gelen boş paket son değeri silmez.

## 2026-10-17 — Bilgisayarı deck'ten açma (firmware 1.17.0)
- İki yol: tam kapalı bilgisayar için Wake-on-LAN (cihaz Wi-Fi'sinden yerel ağın yayın adresine ve 255.255.255.255'e, port 9 ve 7, üç kez sihirli paket: 6 × FF + 16 × MAC). Uykudaki ve USB kablosuyla takılı bilgisayar ayrıca USB remote wakeup ile uyanır (`USB.usbAttributes(... | TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP)`, askıya alınırken bilgisayar izin verdiyse `tud_remote_wakeup()`).
- Hedefler: her masaüstü uygulaması bağlanınca kendi kablolu ağ kartını `wol_add {name, mac}` ile kaydeder (fw ≥ 1.17.0). Cihaz en çok 3 bilgisayar tutar (NVS `vdwol`, ad 24 bayt); aynı ad ya da aynı MAC gelirse kayıt yenilenir, dolunca en eskisi düşer. Diğer komutlar: `wol_list` (→ `targets`, `wifi`), `wol_del {name}`, `wol_send` (→ `sent`, hata `no_wifi` / `no_targets`); `hello` → `wol` sayısı.
- A / B tuşu: hızlı kimlik `__wake` ("Bilgisayarı aç", yeşil güç rozeti). Kayıtlı bilgisayarların hepsine paket gider.
- Uygulama MAC'i `app/wol.js` ile seçer: sanal kartlar (VPN, Hyper-V, WSL, Docker, Bluetooth) ve rastgele MAC atlanır, kablolu kart öne alınır; macOS'te Ethernet / Wi-Fi ayrımı yapılmaz.
- Windows ayarları `app/wol-setup.ps1` (sensörle aynı tek UAC başlatıcısı): ağ kartında `*WakeOnMagicPacket` ve `S5WakeOnLan`, Realtek güç tasarrufları kapalı, `Set-NetAdapterPowerManagement -WakeOnMagicPacket Enabled`, ağ kartı ve deck (VID 303A) için `powercfg /deviceenablewake`, hızlı başlatma kapalı (`HiberbootEnabled=0`).
- BIOS Windows'tan değiştirilemez. Gigabyte H810M K için: Settings → Power → ErP Disabled (kullanıcının BIOS'unda ayrı Wake on LAN satırı yok; ErP kapalıyken ağ kartı S5'te uyanık kalır), Settings → IO Ports'ta Onboard LAN Enabled. Bilgisayar Ethernet kablosuyla bağlı olmalı. Mac yalnız uykudan uyanır ("Ağ erişimi için uyandır").

## 2026-10-17 — Tuşlar özelleştirilebilir, bir tuşa birden çok komut (firmware 1.18.0)
- Ayar `keys` {a, b, knob, pwr, pwrOn, rst}: her biri en çok 4 komutluk liste. Komutlar: uygulama kimliği, `__media` / `__system` / `__connections` (ekran aç), `__mic` / `__mute` / `__wake`, cihaz komutları `__screen` (ekranı kapat / aç), `__home` (ana sayfa), `__restart`, `__off` (derin uyku).
- Sıra: komutlar listedeki sırayla çalışır; `__off` ve `__restart` her zaman en sona kalır.
- `knob`: yalnız ana sayfada döndürgece basma (eski `home.pressApp`). Diğer ekranlarda döndürgeç ve A / B ekranın kendi işini yapar, basılı tutmak ana sayfa.
- `pwr`: güç tuşu kısa basış (varsayılan `__screen`). 2 sn basılı tutmak her zaman kapatır, kapalıyken basmak her zaman açar — değiştirilemez, cihaz kilitlenmesin diye. Listede `__screen` yoksa basış önce ekranı açar.
- `pwrOn`: cihaz güç tuşuyla derin uykudan açılınca (EXT0) bir kez çalışır; yalnız `__wake`, ekranlar ve `__home`. `__wake` Wi-Fi bağlanana kadar bekler (en çok 30 sn), Wi-Fi ayarlı değilse hemen uyarır. Uyandıran basış tuşun ilk basışı sayılmaz (bırakınca ekran kapanmaz).
- `rst`: reset tuşu kısa basış (varsayılan `__restart`); 2 sn basılı tutmak her zaman yeniden başlatır.
- Eski ayarlar: `keys` yoksa A / B = `quick.a` / `quick.b`, knob = `home.pressApp`, güç = ekran, reset = yeniden başlat. Sayfa her yazışta `quick` ve `home.pressApp`'i ilk komuttan doldurur; eski firmware yalnız onları okur.
- Ekran: A / B satırında ilk komut görünür, fazlası "+N".

## 2026-10-17 — Uzun basış komutları (firmware 1.18.1)
- `keys`'e uzun basış listeleri eklendi: `aHold`, `bHold` (0,6 sn), `knobHold` (0,7 sn, yalnız ana sayfa), `pwrHold`, `rstHold` (2 sn). Kısa basış listeleriyle aynı komutlar, en çok 4.
- Varsayılanlar eski davranış: `pwrHold` = `__off`, `rstHold` = `__restart`; `aHold` / `bHold` boşsa uzun basış kısa basışla aynı; `knobHold` boşsa ve diğer ekranlarda basılı tutmak ana sayfaya döner. 1.18.0 ayarlarında olmayan liste varsayılanı alır.
- A / B uzun basış listesi yalnız ekranın kendi işi olmayan yerlerde çalışır (Medya, Ses ve parlaklık, Bağlantılar hariç; Medya'da A basılı = sessiz kalır).
- Güvenlik: güç tuşunu 6 sn basılı tutmak her zaman kapatır, reset tuşunu 6 sn basılı tutmak her zaman yeniden başlatır (liste ne olursa olsun). Kapalıyken güç tuşu her zaman açar.
- Güç tuşunun kısa basış listesine artık `__off` da eklenebilir.

## 2026-10-17 — Wi-Fi hızlı bağlanma ve bağlı kalma (firmware 1.18.2)
- Sorun: kopan bağlantı 20 sn sonra "başarısız" sayılıp ancak 60 sn sonra yeniden deneniyordu; çekirdeğin otomatik yeniden bağlanması bazı kopmalarda hiç denemiyordu. Her deneme bütün kanalları tarıyordu (Bluetooth anteni paylaştığı için birkaç saniye) ve ilk bulunan erişim noktasına bağlanıyordu.
- Hızlı bağlanma: başarılı bağlantının erişim noktası (BSSID) ve kanalı NVS `vdwifi` `bssid` / `ch`'ye yazılır (yalnız değişince). Sonraki deneme doğrudan oraya gider; 6 sn içinde olmazsa hemen tam tarama (en güçlü erişim noktası, `WIFI_CONNECT_AP_BY_SIGNAL`, `WIFI_ALL_CHANNEL_SCAN`). Yeni ağ seçilince kayıtlı erişim noktası silinir.
- Bağlı kalma: çekirdeğin otomatik yeniden bağlanması kapalı, yerine `wifiPoll`: kopunca 0,5 sn sonra yeniden dener; tam deneme başarısızsa 5 / 10 / 20 / 40 / 60 sn bekler, hep dener; şifre hatasında 60 sn. Deneme, sürücünün bağlantı kesildi olayıyla hemen biter (zaman aşımını beklemez); kendi `disconnect`'imizin olayı (ASSOC_LEAVE) sayılmaz.
- Neden: kesilme nedeni `wifi_status` → `reason` (`pass` şifre / el sıkışma, `noap` ağ bulunamadı, `other`) ve `retry` (sn). Cihaz ve ayar sayfası "Şifre yanlış olabilir", "Ağ bulunamadı (modeme uzak ya da 5 GHz)" gösterir.
- Uyum: en düşük güvenlik WPA-PSK (eski WPA / WPA2 karışık modemler), cihaz ağda "GameDeck" adıyla görünür. Modem uykusu Bluetooth için açık kalır. ESP32-S3 yalnız 2,4 GHz'e bağlanır.

## 2026-10-17 — En çok 20 uygulama (firmware 1.18.3)
- Uygulama sınırı 16'dan 20'ye çıktı (`MAX_APPS`, Store.h ve ayar sayfası). Ek yük: 4 ikon × 8 KB LittleFS / PSRAM, ayarda ~1,2 KB; 16 KB ayar sınırının çok altında. PSRAM yoksa ekranda yine 6 ikonluk önbellek kullanılır.
- Eski firmware 16'dan sonrasını sessizce atardı; kartta 1.18.3'ten eski firmware varken 16'dan fazla uygulama yazılmaz, ayar sayfası önce güncellemeyi ister.

## 2026-10-18 — Bluetooth hızlı yeniden bağlanma ve "Bluetooth ile bağlan" düğmesi (uygulama, firmware değişmedi)
- Sorun: cihaz yeniden başlayınca uygulama her denemede yeniden tarama yapıyordu (`requestDevice`, 8 sn'ye kadar seçici bekleme); tarama cihazı görmezse bekleme 12 sn → 5 dk'ya uzuyordu.
- Hızlı yol: sayfa son konuştuğu cihaz nesnesini (`lastBleDev`) ya da daha önce izin verilmiş cihazı (`navigator.bluetooth.getDevices()`, ayardaki adla) tutar ve önce doğrudan `gatt.connect()` dener (8 sn). Eşleşmiş cihaza işletim sistemi adresiyle bağlanır, tarama ve eşleştirme penceresi olmaz. Olmazsa eski yol: tarama.
- Bilinen cihaz varken otomatik deneme aralığı en çok 15 sn (kopmadan sonraki 3 dk 4 sn); bilinmeyen cihazda eski geri çekilme (eşleştirme penceresini tekrar tekrar açtırmamak için).
- Üst çubukta "USB ile bağlan"ın yanında "Bluetooth ile bağlan" (bağlıyken gizli). Masaüstü uygulamasında 25 sn boyunca adı ayardakinden farklı olsa da yakında tek Game Deck varsa onu seçer; olmazsa nedenini ve eşleştirme adımlarını gösterir.

## 2026-10-22 — Cihaz bilgisayardan sonra açılınca Bluetooth, boştayken yardımcılar, uzaktan açma metni (uygulama, firmware değişmedi)
- Sorun: bilgisayar açılınca uygulama da açılıyor; deck o sırada kapalıysa tarama cihazı görmüyor, otomatik deneme 12 sn → 30 sn → 1 dk → 5 dk geri çekiliyordu. Deck sonradan açılınca bağlanmak 5 dakikaya kadar sürüyordu, kullanıcı "bağlanmıyor" diye gördü. Uygulama yeni açıldığında `lastBleDev` olmadığı için 15 sn'lik hızlı yol da işlemiyordu.
- Çözüm: tarama cihazı hiç görmediyse (`requestDevice` reddi, hata `unseen`) eşleştirme penceresi çıkması mümkün değil; bu durumda geri çekilme büyümez, 20 sn'de bir denenir ve günlüğe bir kez yazılır. Cihaz görülüp bağlantı başarısız olursa eski geri çekilme sürer (eşleşmesi bir tarafta silinmiş cihaz için). Pencere öne gelince ve bilgisayar uykudan dönünce hemen denenir (uykudan dönüş 3 dk boyunca 4 sn).
- Windows "eşleşmiş mi" kontrolü ada ek olarak Game Deck GATT servis düğümüne de bakar (`BTHLEDEVICE\{7D9A0001-…}`): Windows eşleştirme anındaki adı tutar, sonradan adı değişen cihaz hiç otomatik denenmiyordu.
- Boşta: cihaz 60 sn bağlı değilse ölçüm yardımcıları (win-stats.ps1, nvidia-smi, macmon, netstat, ping) ve medya / Outlook PowerShell yardımcıları durur; bağlanınca ölçüm hemen, diğerleri ilk istekte yeniden başlar. Hava, konum ve kur güncellemesi sürer.
- Güncelleme kontrolü: ilk kontrol açılıştan 15 sn sonra, çoğu zaman ağ hazır olmadan yapılıyordu; başarısız otomatik kontrol 5 dk arayla en çok 3 kez yeniden denenir (önce 6 saat "Hata" kalıyordu).
- Uzaktan açma: `wol-setup.ps1` BOM'suz UTF-8'di; Windows PowerShell 5.1 BOM'suz betiği ANSI kod sayfasıyla okuduğu için Türkçe metinler "ayarlarÄ±", "aÃ§Ä±k" görünüyordu. Betik BOM ile kaydedildi; Türkçe harf içeren her `app/*.ps1` için test var. Sonuç metninin satır sonları sayfada korunur.

## 2026-10-31 — Bluetooth: cihaz açıkken "bulunamadı" (firmware 1.18.4)
- Neden 1 (firmware): cihaz 2 bağlantıdan sonra reklamı (advertising) kesiyordu. Mac ve Windows klavye bağlantısını birlikte tutunca Windows uygulamasının taraması cihazı hiç görmüyordu. Artık NimBLE'nin izin verdiği 3 bağlantıya kadar reklam sürer.
- Bekçi (`bleAdvWatch`, döngüde 3 sn'de bir): bağlantı sayısı yığından okunur (kaçan bir geri çağrı sayacı yüksek bırakıp reklamı kalıcı kapatabiliyordu); boş yer varken reklam durmuşsa yeniden başlatılır.
- Neden 2 (uygulama): seçici yalnız ayardaki adla eşleşen cihazı alıyordu; Windows / macOS eşleşmiş cihazın eski adını ("Volkan Deck") ya da boş ad bildirebilir. Artık 10 sn içinde adla bulunamazsa, taramada (zaten Game Deck servisiyle sınırlı) tek bir deck varsa ve adı boş / "deck" içeriyorsa o alınır (`pickOnlyDeck`). İki deck varsa yine yalnız adla.
- Tanı: başarısız taramada görülen adlar uygulama günlüğüne yazılır ("taramada hiç Game Deck görünmedi" ya da "taramada görünen: … · aranan ad: …").

## 2026-11-02 — Bluetooth: gerçek cihazla ölçüm ve bağlantı yarışları (firmware 1.18.5, uygulama)
- Ölçüm (Sencer'in Windows'u, TP-Link Realtek USB Bluetooth adaptörü, deck pille, Wi-Fi açık, fw 1.18.4; Python bleak ile veri kanalına doğrudan): 2 dk'da 112 `hello`, 0 hata / 0 kopma, medyan 67 ms; yükleme ~4 KB/s (240 baytlık yanıtlı yazma), 16 KB 3,9 sn; `get_config` ~19 KB/s. Uygulama açılınca 6–7 sn'de Bluetooth'a bağlanıyor (hemen yeniden açılsa da). Windows uygulama kapanınca veri servisini ~21 sn kilitli tutuyor; uygulamayı etkilemiyor. Bluetooth yazmalarında `send()` süresi 3× + 1 ms/bayt (16 KB ≈ 31 sn), zaman aşımı riski yok.
- Windows olay günlüğünde adaptör için 24–29 Ekim arası yüzlerce "Bağdaştırıcıya gönderilen komut zaman aşımına uğradı" (BTHUSB 3) vardı; test sırasında hiç yoktu. Aralıklı kopmaların en olası nedeni bu adaptör (USB seçici askıya alma, yanındaki USB Wi-Fi adaptörü, USB 3.0 paraziti); yazılımla düzeltilemez.
- Uygulama: tek bağlantı denemesi (`connectCur`, `web/body.html`). Otomatik döngü, "USB ile bağlan", "Bluetooth ile bağlan" ve takılma kuralı aynı anda iki deneme çalıştırabiliyordu; ikisi de global `port`'u yazıyor, kaybeden denemenin açtığı USB portu açık kalıyordu (USB ancak uygulama yeniden açılınca çalışıyordu). Kurallar: otomatik deneme bir deneme sürerken atlanır (`"busy"`, başarısız deneme sayılmaz; tarayıcıdaki ayar sayfası deneme bitince bir kez daha dener) ve bağlantı varsa hiç başlamaz. Tıklama süren Bluetooth denemesini (tarama, ~75 sn'ye kadar) bırakıp hemen başlar; USB denemesini bekler (milisaniyeler sürer ve bütün USB denemeleri aynı SerialPort nesnesini kullanır, iki kez açmak ikisini de bozar), en çok 20 sn. Aynı tıklama 30 sn içinde tekrar gelirse yok sayılır. Bırakılan deneme (`connectAbandon()`: tıklama, takılma kuralı, "Bağlantıyı kes") çağırana hemen döner; sonradan yaptıkları `port` / `writer` / arayüze dokunmaz (`connectGen`): USB portunu kapatır, Bluetooth'ta aynı cihazı kullanan başka oturum varsa yalnız bırakır (`P.detach`, `gatt.disconnect()` o bağlantıyı da düşürürdü). Bluetooth oturum dinleyicileri kapanınca kaldırılır (her yeniden bağlanmada birikiyordu).
- Masaüstü uygulaması: takılma kuralı 120 sn (en yavaş ama ilerleyen deneme ~95 sn) ve tıklamayla / açılışta başlayıp takılan denemeyi de kapsar (otomatik döngüyü kalıcı durduruyordu); çalışan bir bağlantıyı düşürmez. `connecting` bayrağını yalnız onu alan çağrı bırakır (`autoRun`). "Bluetooth ile bağlan" artık 20 sn bekleyip yanına ikinci deneme açmıyor; ana süreçteki 25 sn'lik "adı farklı da olsa al" süresini bağlanmadan hemen önce açar.
- Uygulama: hello sırasında kopan Bluetooth bağlantısı artık "Bağlı · kart yanıt vermiyor" (USB notu) göstermiyor.
- Uygulama: kablo takılı ama USB portu başka programda açıksa (Arduino IDE, tarayıcıdaki ayar sayfası) Bluetooth bağlantısı her döngüde düşürülüyordu (geç → açılamadı → Bluetooth → tekrar). Artık port önce açılıp kapatılarak denenir; açılamazsa Bluetooth'ta kalınır, günlüğe bir kez yazılır.
- Firmware 1.18.5: eşleştirme modunda yeni eşleşen bilgisayar tuşları da alır (erken dönüş `bleLastConn`'u eski bilgisayarda bırakıyordu). Pil seviyesi yalnız değişince bildirilir (2 sn'de bir herkese gidiyordu). 2 sn takılıp yarıda kesilen yanıtın sonuna `\n` gönderilir (bilgisayar yarım satırı sonraki yanıta ekleyip onu da kaybediyordu). Bluetooth alma tamponunda 15 sn'den eski yarım satır silinir (uygulamanın parça başına 6 sn'lik yazma süresinin iki katından fazla) (uygulama yazarken kapanınca Windows bağlantısı açık kaldığı için tampon temizlenmiyordu).
- Firmware 1.18.5: Bluetooth adı en çok 29 UTF-8 bayt, harf sınırında kesilir (`bleName`). 24 harflik Türkçe ad 48 bayt olabiliyordu: tarama yanıtı yarım harfle bitiyor, 31 baytın üstünde GAP adı hiç ayarlanmıyordu. Uygulama (`ble-pick.js` `bleAdvName`) aynı kesmeyle ve tam adla karşılaştırır; Windows eşleşme kontrolü iki adı da arar.
- Bilinçli olarak değişmeyenler: pilde otomatik kapanma varsayılanı 300 sn (uygulamadan gelen veri etkinlik sayılmaz; kullanıcı Ayarlar → Cihaz'dan kapatabilir), eşleşmenin yalnız eşleştirme modunda yapılması, "yalnız bu bilgisayar" modunda diğerlerinin şifrelemeden sonra düşürülmesi. `navigator.bluetooth.getDevices()` Electron 44'te yok; hızlı yol yalnız oturum içinde (`lastBleDev`) çalışır.
- Donanımda doğrulandı (Sencer'in kartı, 1.18.5 USB'den esptool ile, silmeden yüklendi; eşleşmeler korundu, Windows kendiliğinden yeniden bağlandı): 1 dk'da 56 `hello`, 0 hata; yarım satırdan 2 sn sonra gelen komut `json` hatası alıyor (kontrol), 16 sn sonra gelen yanıtlanıyor; 30 sn'de 0 pil bildirimi. USB portu başka programda açıkken eski uygulama Bluetooth'a bağlanıp 2,6 sn sonra kesti ve 95 sn boyunca bağlanamadı; yeni uygulama 8,9 sn'de bağlandı, 95 sn kopmadı, port serbest kalınca USB'ye geçti. Geliştirme modunda (Electron 44.5.1) yeniden açılınca 8–11 sn'de Bluetooth'a bağlandı. Denenmeyenler: macOS, yeni bilgisayar eşleştirip tuş yönü, 29 bayttan uzun ad, yarıda kesilen yanıt.

## 2026-11-03 — Yeni ana sayfa: 2 × 2 kart, RAM (firmware 1.19.0)
- Ana sayfa: animasyon solda tam boy panel (2, 2, 128 × 166), 128 × 128 resmi dikeyde ortada (`HOME_ANIM_Y` = 21). Sağda 4 kart 2 × 2: (132, 15) (227, 15) 91 × 76, (132, 93) (227, 93) 91 × 75. A / B kısayol satırları kaldırıldı (tuşlar aynı çalışır).
- `home.cards` 4 eleman; varsayılan cpu, gpu, fps, ram. Eski 2–3 kartlı ayar ilk kartlarını korur, eksikler fps / ram olur (firmware ve ayar sayfası aynı kural).
- Dar kart (genişlik < 120, `drawNarrowCard`): üstte ad + bir ayrıntı (CPU / GPU yük %, FPS ping, RAM %), ortada değer (26 px), altında bir satır (CPU / GPU watt, FPS 1% low, RAM toplam), en altta çubuk. Saat, hava, döviz, ağ için de dar sürüm var.
- RAM: yeni `stats` grubu `ram` {used, total} GB, 2 sn'de bir; cihazda 10 sn tazelik. Windows: toplam − kullanılabilir (Görev Yöneticisi "Kullanımda"). macOS: `vm_stat` etkin + kablolu + sıkıştırılmış sayfalar (Etkinlik İzleyicisi "Kullanılan bellek"'e yakın). Kartlar sayfasında geniş RAM kartı da var.
- Eko modunda donmuş karede korunan bölgeler yeni animasyon konumuna göre (`HOME_ANIM_Y`).

## 2026-11-04 — Bluetooth takılması: Windows'ta uygulama kendini yeniden başlatır (uygulama, firmware değişmedi)
- Belirti (Sencer'in Windows'u, fw 1.19.0): Bluetooth bağlantısı bir süre sonra kopuyor ve geri gelmiyor; müzik kapağı (ve diğer veriler) Bluetooth'ta gelmiyor. Volkan'ın 1.19.0 güncellemesi bağlantı koduna dokunmamış, neden o değil.
- Ölçüm (uygulama hata ayıklama portuyla izlendi): bağlantı koptuktan sonra aynı uygulama sürecindeki her deneme "Bluetooth: TimeoutError: servis zaman aşımı" veriyor: `gatt.connect()` başarılı, `getPrimaryService` hiç dönmüyor. Aynı anda başka bir programdan (Python / WinRT) önbelleksiz servis keşfi 1,6 sn'de ve okumalar anında çalışıyor; cihaz ve Windows bağlantısı sağlıklı. Takılan süreç kendini toparlamıyor (aynı cihaz, yeni tarama, bütün servisler, 20 sn bekleme: hepsi 30 sn zaman aşımı); sayfayı yenilemek de yetmiyor. Yeni süreç 16–20 sn'de bağlanıyor (9/9). Chromium'un Windows Web Bluetooth katmanının hatası.
- Tetikleyici: bilgisayarın TP-Link (Realtek) Bluetooth adaptörünün takılmaları. Sistem günlüğündeki BTHUSB olay 3 ("Bağdaştırıcıya gönderilen komut zaman aşımına uğradı") anları uygulamanın takıldığı anlarla örtüşüyor (00:29, 00:53, 00:57). Uygulamanın bağlantıyı kendisi kesip yeniden bağlanması da aynı takılmayı tetikliyor (bilerek kesilince 4/4).
- Müzik kapağı ayrı bir hata değil: bağlantı sağlıklıyken kapak Bluetooth'ta da gidiyor (64×64, ~11 KB; uygulamanın `lastArtKey`'i cihaza yazılanla eşleşti).
- Çözüm (`app/companion.js`, `app/main.js` `ble-relaunch`): "servis / okuma kanalı / yazma kanalı / bildirim zaman aşımı" ya da "Cannot retrieve services" art arda 2 kez (bu süreçte hiç Bluetooth bağlantısı olmadıysa 3 kez) görülürse uygulama kendini yeniden başlatır (`app.relaunch`). Yalnız Windows'ta; en az 3 dk arayla, saatte en çok 6 kez (`state.json` `bleRelaunches`); pencere gizliyse yine gizli açılır; kullanıcı penceredeyken (odak) kapatılmaz, ayar sayfası uyarı gösterir, pencereden çıkınca yeniden başlar. Günlüğe nedeni ve sistem günlüğünde son 15 dk'daki BTHUSB 3 sayısı yazılır (`ble-adapter-timeouts`), adaptör önerisiyle.
- Donanımda doğrulandı (geliştirme modu, gizli pencere, USB portu sessizce tutularak Bluetooth'ta): kopma 01:08:53 → kendini yeniden başlatma 01:09:18 → Bluetooth 01:09:54; ardından 3 dk kesintisiz, kapak gitti.
- Kalıcı çözüm donanımda: adaptörü USB 2.0 portuna ya da uzatma kablosuna takmak (yanındaki USB Wi-Fi adaptöründen uzak), Aygıt Yöneticisi'nde güç tasarrufunu ve USB seçici askıya almayı kapatmak, sürücüyü güncellemek ya da adaptörü değiştirmek.

## 2026-12-26 — Ses, parlaklık ve şarkı her ekrandan; sade ayar sayfası (firmware 1.20.0, uygulama)
- Sorun (Sencer): sese ve parlaklığa ulaşmak için Menü'ye gidip üç dört kez basmak gerekiyordu; ayar sayfası karışıktı.
- Basılı tut + çevir, her ekranda: A = ses, B = ekran parlaklığı, döndürgeç = sonraki / önceki şarkı (varsayılan; `keys.aTurn/bTurn/knobTurn` ile değişir). Ekranda 1,4 sn'lik küçük kart görünür. Çevirince tuşun kendi işi çalışmaz. A / B'nin kısa basışı artık her zaman bırakınca çalışır.
- Tuşlar (Sencer: "A'ya B'ye istediğimizi koyabilelim"): A, B ve döndürgecin dörder hareketi var: bas, çift bas, basılı tut, basılı tutup çevir (`keys.aDbl`, `bDbl`, `aTurn`, `bTurn`, `knobTurn` eklendi). Atanan iş her ekranda çalışır; istisna: Hızlı panel ve Bağlantılar'da A (Bluetooth). Çift bas atanan tuşta tek basış 280 ms bekler. Tutma ile tutup çevirme birlikteyse tutma işi bırakınca çalışır.
- Yeni işler: `__play __next __prev __player __game __host __lock __shot __clip __desk`; çevirme işleri: `__tvol __tbright __ttrack __tdeck __tseek __tscroll __tzoom`. Kilit, ekran görüntüsü, kayıt ve masaüstü işletim sisteminin kendi kısayoluyla gider.
- Eski ayarlar korunur; yalnız yeni çevirme satırları varsayılanla dolar. İlk kurulumda A = mikrofon, B = oynat / duraklat.
- Ana sayfa (`home.layout`): `clock` (varsayılan, büyük saat + yanında görsel) ya da `cards` (görsel + dört kart). Alt satırda A ve B'nin işi yazar. Medya: büyük kapak, şarkı adı, tam boy ilerleme.
- Oyun modu: Windows'ta masaüstü uygulaması öndeki programa bakar, 3 sn sonra açar; oyun kapanınca ya da 20 sn arkada kalınca kapatır. `home.gameCards` açıksa saat yerine dört kart gelir. "Bu bir oyun / değil" listesi bilgisayarda durur, cihaza yazılmaz. Mac'te algılama yok, `__game` tuşuyla açılır.
- Bilerek yapılmadı: bas-konuş, oyuna özel tuş takımı. (Ses çıkışı ve müzik sesi 1.21.0'da geldi.)
- Hızlı panel (`__quick`): ses, parlaklık ve çalan şarkı tek ekranda. Çevir = ayarla, bas = ses ↔ parlaklık, A = oynat / duraklat, A basılı = sessiz, B = sonraki; basılı tut ya da 6 sn dokunmamak kapatır. Her tuşa atanabilir.
- Çift basış (`keys.knobDbl`, varsayılan `["__quick"]`, 280 ms): ana sayfa, uygulamalar ve Kartlar. Medya'da oynatıcı değiştirmeye devam eder. Bedeli: uygulamalarda tek basış 280 ms bekler; liste boşaltılırsa bekleme kalkar. Tek basışın işi yoksa (Kartlar, boş ana sayfa tuşu) panel ilk basışta açılır.
- Menü kaldırıldı (Sencer: "sağa kaydırdıkça göreceğim, sırasını belirleyebileceğim"). Bütün ekranlar ve uygulamalar tek listede: ana sayfa başta, sağa çevirdikçe ayardaki sırayla gelir. Uygulama kısayolu zorunlu değil; hiç uygulama olmadan da çalışır.
- Ayar: `wheel` = ana sayfadan sonraki sıra (`__widgets`, `__media`, `__system`, `__connections`, uygulama kimlikleri). Neyin cihazda olduğunu yine `pages.*.enabled` ve `apps[].inWheel` söyler (eski firmware bunları okur). Sırada olmayan açık öğe sona eklenir; `wheel` yoksa önce ekranlar, sonra uygulamalar. Liste tamamen boşsa ana sayfa gösterilir.
- Listede olmayan bir ekranı tuş açarsa o ekran geçerli ekranın üstünde açılır; çevirmek ya da basılı tutmak kapatır ("ekranı kapalı" uyarısı kalktı).
- Çevirmek her ekranda sonraki / önceki ekrana geçer. Ses ve parlaklık: bas = ses, bas = parlaklık, bas = bitti (6 sn sonra kendisi biter). Bağlantılar: bas = satır seç. Medya: ses için basılı tut + çevir.
- GIF: kare süreleri her zaman dosyadan gelir ve cihaza gönderilir (10 ms ve altı 100 ms sayılır, tarayıcılar gibi). 60 kareden uzun dosyada atlanan karelerin süresi kalan kareye eklenir, döngü süresi değişmez. FPS ayarı kalktı; "İnce ayar"da Yavaş / Normal / Hızlı var. Kabloyla bağlıysa dosya seçilince kendiliğinden gönderilir.
- Hızlı çevirince ses / parlaklık adımı 2–3 kat büyür.
- Performans: ana sayfada iki tam çizim arasında yalnız animasyon karesi gönderilir; uygulama açma olayı halka animasyonundan önce gider. Uygulama penceresi gizliyken önizleme çizilmez.
- Protokol: `select` olayında yeni değer `quick`; uygulama bu sırada medya / ses verisini hızlı ritimde yollar.
- Koyu temada kart zemini tam siyah (1.20.1, Sencer: "gri arkaplan kötü oluyor, full siyah istiyorum"); #0F1012 ekranda gri görünüyordu. Koyu GIF'in siyaha yakın zemini (yaklaşık #17171A'ya kadar) cihazda ve önizlemede siyaha çevrilir; açık tema GIF'i değişmez.
- Ana sayfanın solu (Sencer): `wheel` içindeki `__home` ana sayfanın yerini gösterir. Ondan önceki ekranlar sola, sonrakiler sağa çevirince gelir; `__home` yoksa ana sayfa başta durur. Ana ekrana dönüş ve açılış her zaman ana sayfaya gider.
- Cihaz ayarları 6 bölüm: Cihaz, Ekran, Ana ekrana dönüş, Güç, Bağlantılar ve ekler, Güncelleme. Bluetooth sorunları, Bellek, Montaj (yön, 180°, tık sinyali), klavye ile açma ve güncelleme kanalı Geliştirici → İleri ayarlar'da.
- Açık tema saf beyaz (1.20.4, Sencer): zemin ve kartlar #FFFFFF. Açık GIF'in beyaza yakın zemini ve eski sürümlerin eklediği krem (#ECE8E0) da beyaza çekilir (`animWhite`). Ana sayfadaki dört kartın küçük yazıları 14 px kalın (`fB14`, 26 px'ten alan ortalamasıyla üretildi) ve tam yazı renginde; sığmayan 12 px olur, 100 ms üstü ping kırmızıdır. Büyük sayı 2 px yukarıda, alt satır 2 px aşağıda (1.20.5): RAM'in virgülü alt satıra değiyordu; RAM virgüllü kalır (Sencer).
- Hızlı panelde A ve B, Medya ekranındaki gibi kendilerine atanan işleri yapar: bas, çift bas, basılı tut (1.20.3, Sencer). Atanmamışsa A = oynat / duraklat, A basılı = sessiz, B = sonraki.
- Döndürgece 3 kez basmak (`keys.knobTpl`, varsayılan `["__game"]`, 1.20.2, Sencer): oyun modunu elle açar / kapatır. Ana sayfa, uygulamalar, Kartlar ve Medya. Hızlı panel yine ikinci basışta beklemeden açılır, üçüncüde kapanır; yalnız Medya'da oynatıcı değişimi 0,35 sn bekler. Ses ve parlaklık ile Bağlantılar'da basışlar ekranın kendi işidir.
- Bluetooth kopunca (Windows, 2026-12-26, cihazda ölçüldü): yaklaşık yarım saniye içinde yeniden bağlanmak her seferinde çalışıyor; 1,2 sn ve sonrası o süreçte hep "servis zaman aşımı" veriyor. Uygulama bu yüzden koptuğu anda, USB'ye ve eşleşmeye bakmadan bağlanır (`bleQuick`). Uzun kapalı kalan cihazda eski çözüm geçerli: uygulama kendini yeniden başlatır.
- Şarkı kapağı (Windows, 2026-12-26): PowerShell, WinRT akışını okuyamıyordu; kapak hep hata verip geç kalarak iTunes'tan geliyordu. `AsStreamForRead` ile 7–20 ms'de okunuyor. Kapak yoksa 4 kısa denemeden sonra aynı seferde iTunes'a bakılır; tarayıcıdaki YouTube Music'te yalnız Windows'un verdiği kapak kullanılır. Bluetooth'ta da Medya ekranı 0,5 sn'de bir sorulur; sonraki / önceki şarkıdan 0,25 ve 0,6 sn sonra ek sorgu yapılır.
- Hız (uygulama, cihazda ölçüldü): Bluetooth yazımı 509 baytlık parçalarla ve yalnız her 8. parçada onay bekleyerek yapılır; uygulama ilk mesajını atınca cihaz 7,5–15 ms bağlantı aralığı ister (1.20.2; 15–30 ms istemek fayda etmedi). Aynı oturumda 11 KB kapak: eski yöntem 4,9 sn, yeni yazım 0,87 sn, aralık isteğiyle 0,42 sn. Windows'un kendi aralığı oturumdan oturuma değişir, kıyas aynı oturumda yapılmalı. Kablo takılınca / çıkınca 3 sn'lik tur beklenmez; kablo çıkınca Bluetooth'a 2,5 sn sonra geçilir (yeniden başlayan cihaz o sürede USB'ye döner). USB `hello` 800 ms'de bir tekrarlanır. Kapak önbelleği 40 şarkı; gelmeyen kapak 1,2 / 2,4 sn sonra yeniden istenir.
- Ayar sayfası: uygulama ekleme tek düğmede, kart seçimi açılır listede, tuş komutları tek listede, seyrek kullanılan cihaz ayarları (Wi-Fi, uzaktan açma, bellek) kapalı bölümlerde.

## 2026-12-26 — Mikrofon işareti, müzik sesi, ses çıkışı (firmware 1.21.0, uygulama)
- Kurul (Astra, Opus, Fable, Neon; Opus kör oyladı) önerdi, Sencer seçti.
- Mikrofon kapalıyken her ekranın üst satırında kırmızı işaret; tuşa basınca 2 sn büyük KAPALI / AÇIK. Yalnız Windows / macOS mikrofonunu bilir, Discord'un içinden susturmayı görmez.
- `sys` artık Ses ve parlaklık ekranı kapalıyken de gönderilir; önceden mikrofon tuşu 12 sn sonra çalışmıyordu.
- `__tmusic` (tutup çevir): yalnız oynatıcının sesi. Windows'ta ses karıştırıcı oturumu, macOS'te Spotify / Music'in kendi sesi (Mac'te denenmedi). `sys.music` (-1 / null: kapalı), `sys.musicName`; cihazdan `{evt:sys, music}`.
- `__out`: sıradaki ses çıkışı, yalnız Windows. Belgesiz IPolicyConfig; konsol ve medya rolleri değişir, iletişim rolüne dokunulmaz (SteelSeries Sonar gibi sanal kanallar bozulmasın). Seçilen çıkışlar bilgisayara özel, `localStorage` `gamedeck.outputs`. `{evt:sys, output:1}` → `{cmd:out, ok, name}`.
- Çift ve üç kez basma süresi 0,5 sn (`DBL_MS`, 1.21.1, Sencer; önce 0,28 sn). Çift basmaya iş verilen tuşta tek basış da 0,5 sn bekler.
- Hiçbir şey çalmıyorken oynat (Sencer): `pages.media.launch` `none` (varsayılan) artık son kullanılan oynatıcıyı, yoksa Spotify'ı (Mac: Apple Music) açar; hiçbir şey açılmasın istenirse `off`. Cihaz `off`u `none` sayar, kararı uygulama verir. Yalnız uygulama değişti.
- 1.21.2: A / B çift basması basışların yaklaşık yarısında iki tek basış sayılıyordu (1.20.0'dan beri). `now | 1` 1 ms ileri gidince işaretsiz `now - p` taşıyordu. Bekleme başlangıcı `now ? now : 1` yazılır.

## 2026-12-26 — Ana sayfada büyük GIF (firmware 1.22.0, Sencer)
- Saatli ana sayfada görsel 128×128 yerine 160×160 (x 158, y 5). Pil, bağlantı, Wi-Fi ve mikrofon işaretleri saatin üstüne geçti; 1.22.1'den beri en soldan başlar (Bluetooth, Wi-Fi, kablo, pil, mikrofon; Sencer); B tuşu A'nın hemen sağında. Saat 58'den 50 px'e indi (`fN50`, 58 px'ten alan ortalamasıyla üretildi). Kartlı düzen ve oyun görünümü değişmedi (128×128).
- Alt satırda yer 152 px: tutup çevirme etiketi ana sayfada yalnız işin adıdır (Ses, Parlaklık, Şarkı).
- `anim_begin` 160×160 ya da 128×128 kabul eder; dosya başlığındaki boyut kullanılır. Alanla aynı boyda olmayan kare cihazda yumuşatılarak ölçeklenir: eski 128'lik GIF silinmez, büyütülür; net görünmesi için dosya yeniden seçilir. Uygulama 1.22.0'dan eski cihaza 128 gönderir.
- Bellek: 60 kare 160×160 = 3 MB. İki tema + geçici dosya 9,2 MB, LittleFS 11,9 MB. Ek belleğe sığmazsa kareler flash'tan okunur.
