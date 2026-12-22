XFCE Fan Control
Wtyczka panelu XFCE do odczytu i sterowania kanałami wentylatorów udostępnionymi przez Linux hwmon.

Uwaga: kontrola wentylatorów zależy od sterownika i sprzętu. PWM jest surowym sygnałem i nie gwarantuje określonej prędkości RPM.

Funkcje
Ręczne sterowanie kanałami PWM z suwakiem aktualizowanym na bieżąco.
Dedykowana ikona wentylatora na panelu XFCE.
Czarne obramowania przycisków, szyn i uchwytów suwaków.
Sześć programowych profili: cichy, normalny, wydajne chłodzenie, ultra cichy, średni i super wydajność.
Odwrócenie skali PWM.
Bieżący odczyt PWM i RPM, jeśli sterownik udostępnia fanN_input.
Zapamiętywanie trybu, profilu, odwrócenia oraz ręcznych nastaw.
Ograniczony pomocnik Polkit dla kanałów PWM, gdy zapis wymaga uprawnień administratora.
Wymagania
Linux z hwmon i sterownikiem wystawiającym pwmN oraz pwmN_enable.
XFCE Panel 4.16 lub nowszy.
GTK 3, Meson, Ninja, gettext, kompilator C i libxfce4panel-2.0.
Polkit i pkexec do zmian wymagających uprawnień administratora.
Budowanie i instalacja
Zainstaluj pakiety deweloperskie GTK 3 i XFCE Panel dla swojej dystrybucji. Następnie z katalogu repozytorium:

meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
xfce4-panel -r
Po instalacji dodaj Fan Control w oknie Elementy panelu. Przy pierwszym zapisie wymagającym uprawnień Polkit poprosi o uwierzytelnienie administratora.

Do samej kompilacji, bez instalowania, uruchom tylko dwa pierwsze polecenia. Kompilacja nie wymaga uprawnień administratora.

Licencja
GPL-3.0-only. Pełny tekst znajduje się w pliku LICENSE.

Język
Polski interfejs jest używany przy polskim locale systemowym. Dla każdego innego locale program wybiera tłumaczenie angielskie.

English version: README.en.md.
