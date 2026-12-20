# XFCE Fan Control

Wtyczka panelu XFCE do odczytu i sterowania kanałami wentylatorów udostępnionymi przez Linux `hwmon`.

**Uwaga:** kontrola wentylatorów zależy od sterownika i sprzętu. PWM jest surowym sygnałem i nie gwarantuje określonej prędkości RPM.

## Funkcje

- Ręczne sterowanie kanałami PWM z suwakiem aktualizowanym na bieżąco.
- Dedykowana ikona wentylatora na panelu XFCE.
- Czarne obramowania przycisków, szyn i uchwytów suwaków.
- Sześć programowych profili: cichy, normalny, wydajne chłodzenie, ultra cichy, średni i super wydajność.
- Odwrócenie skali PWM.
- Bieżący odczyt PWM i RPM, jeśli sterownik udostępnia `fanN_input`.
- Zapamiętywanie trybu, profilu, odwrócenia oraz ręcznych nastaw.
- Ograniczony pomocnik Polkit dla kanałów PWM, gdy zapis wymaga uprawnień administratora.

## Wymagania

- Linux z `hwmon` i sterownikiem wystawiającym `pwmN` oraz `pwmN_enable`.
- XFCE Panel 4.16 lub nowszy.
- GTK 3, Meson, Ninja, gettext, kompilator C i `libxfce4panel-2.0`.
- Polkit i `pkexec` do zmian wymagających uprawnień administratora.

## Budowanie i instalacja

Zainstaluj pakiety deweloperskie GTK 3 i XFCE Panel dla swojej dystrybucji. Następnie z katalogu repozytorium:

```sh
meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
xfce4-panel -r
```

Po instalacji dodaj **Fan Control** w oknie **Elementy panelu**. Przy pierwszym zapisie wymagającym uprawnień Polkit poprosi o uwierzytelnienie administratora.

Do samej kompilacji, bez instalowania, uruchom tylko dwa pierwsze polecenia. Kompilacja nie wymaga uprawnień administratora.

## Tryby automatyczne

Profile działają w przestrzeni użytkownika. Co 3 sekundy wtyczka odczytuje najwyższą dostępną temperaturę i wylicza wspólną wartość PWM dla sterowalnych kanałów. Profil działa, dopóki uruchomiona jest wtyczka; nie programuje krzywej sprzętowej BIOS/UEFI.

Profil **Ultra cichy** używa 20% przy 30°C, 25% przy 50°C, 35% przy 70°C, 60% przy 85°C i 100% przy 95°C. Profil **Średni** odwzorowuje punkty z wykresu: 33% przy 29°C, 41% przy 54°C, 51% przy 78°C, 68% przy 91°C oraz 100% przy 99°C. Profil **Super wydajność** używa 40% przy 25°C, 60% przy 35°C, 80% przy 45°C i 100% przy 55°C. Pomiędzy punktami wartość jest interpolowana liniowo; poza zakresem pozostaje wartość z najbliższego końcowego punktu. Nowe, niezapisane suwaki ręczne zaczynają na 30%; zapamiętane nastawy pozostają zachowane. Sprawdź temperatury pod obciążeniem, szczególnie przy profilach Ultra cichy i Super wydajność.

Numer kanału PWM nie musi odpowiadać numerowi fizycznego wentylatora. RPM jest wyświetlane tylko wtedy, gdy sterownik udostępnia atrybut `fanN_input`.

## Bezpieczeństwo i ograniczenia

- Wtyczka nie działa jako root i nie zmienia uprawnień sysfs.
- Pomocnik Polkit akceptuje tylko atrybuty `pwmN` i `pwmN_enable` wewnątrz `hwmon` oraz sprawdza zakres PWM.
- Zmiana PWM może zatrzymać lub spowolnić wentylator. Podczas konfiguracji sprawdzaj temperatury urządzeń, szczególnie przy profilu Ultra cichym.
- Nie wszystkie laptopy i wentylatory udostępniają sterowanie przez standardowy interfejs `hwmon`.
- Profile korzystają z najwyższego odczytanego czujnika temperatury jako wspólnego sygnału, dlatego należy sprawdzić je na docelowym komputerze.
- Sposób zgłaszania problemów bezpieczeństwa opisuje [SECURITY.md](SECURITY.md).

## Język

Wtyczka wybiera język na podstawie lokalizacji systemowej (`LC_MESSAGES`). Zawiera polskie i angielskie tłumaczenia; angielski uruchamia się automatycznie, gdy system ma ustawiony angielski. Do kompilacji potrzebne są narzędzia gettext, w tym `msgfmt`.

## Licencja

GPL-3.0-only. Pełny tekst znajduje się w pliku [LICENSE](LICENSE).

English version: [README.en.md](README.en.md).
