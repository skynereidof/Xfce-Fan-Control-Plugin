# XFCE Fan Control

Wtyczka panelu XFCE do odczytu i sterowania kanałami wentylatorów udostępnionymi przez Linux `hwmon`.

**Uwaga:** kontrola wentylatorów zależy od sterownika i sprzętu. PWM jest surowym sygnałem i nie gwarantuje określonej prędkości RPM. AMDGPU jest tylko do odczytu.

## Funkcje

- Ręczne sterowanie kanałami PWM z suwakiem aktualizowanym na bieżąco.
- Trzy programowe profile: cichy, normalny i wydajne chłodzenie.
- Odwrócenie skali PWM.
- Bieżący odczyt PWM i RPM, jeśli sterownik udostępnia `fanN_input`.
- Zapamiętywanie trybu, profilu, odwrócenia oraz ręcznych nastaw.
- Ograniczony pomocnik Polkit dla kanałów PWM, gdy zapis wymaga uprawnień administratora.
- AMDGPU: odczyt PWM/RPM bez prób zapisu.

## Wymagania

- Linux z `hwmon` i sterownikiem wystawiającym `pwmN` oraz `pwmN_enable`.
- XFCE Panel 4.16 lub nowszy.
- GTK 3, Meson, Ninja, kompilator C i `libxfce4panel-2.0`.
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

Numer kanału PWM nie musi odpowiadać numerowi fizycznego wentylatora. RPM jest wyświetlane tylko wtedy, gdy sterownik udostępnia atrybut `fanN_input`.

## Bezpieczeństwo i ograniczenia

- Wtyczka nie działa jako root i nie zmienia uprawnień sysfs.
- Pomocnik Polkit akceptuje tylko atrybuty `pwmN` i `pwmN_enable` wewnątrz `hwmon`, sprawdza zakres PWM i odmawia zapisu do AMDGPU.
- Zmiana PWM może zatrzymać lub spowolnić wentylator. Podczas konfiguracji sprawdzaj temperatury urządzeń.
- Nie wszystkie laptopy i wentylatory udostępniają sterowanie przez standardowy interfejs `hwmon`.
- Profile korzystają z najwyższego odczytanego czujnika temperatury jako wspólnego sygnału, dlatego należy sprawdzić je na docelowym komputerze.
- Sposób zgłaszania problemów bezpieczeństwa opisuje [SECURITY.md](SECURITY.md).

## Licencja

GPL-3.0-only. Pełny tekst znajduje się w pliku [LICENSE](LICENSE).

English version: [README.en.md](README.en.md).
