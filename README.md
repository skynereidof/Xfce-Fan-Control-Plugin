# XFCE Fan Control

Wtyczka do panelu XFCE służąca do odczytu i sterowania kanałami PWM wentylatorów, udostępnianymi przez mechanizm `hwmon` w systemie Linux.

## Cechy

- Ręczne sterowanie PWM z aktualizacją wartości w czasie rzeczywistym za pomocą suwaka.
- Dedykowana ikona wentylatora w panelu XFCE.
- Czarne obramowania przycisków, ścieżek suwaków oraz samych suwaków.
- Sześć profili programowych: Ultra Quiet (bardzo cichy), Quiet (cichy), Normal (normalny), Cooling (chłodzenie), Medium (średni) oraz Super Performance (wysoka wydajność).
- Odwrócona skala PWM.
- Bieżący odczyt wartości PWM oraz prędkości obrotowej (RPM), o ile sterownik udostępnia parametr `fanN_input`.
- Trwałe zapisywanie ustawień: trybu, profilu, odwrócenia skali oraz wartości ręcznych.
- Ograniczony moduł pomocniczy Polkit do operacji zapisu wymagających uprawnień administratora.

  ## Wymagania

- Panel XFCE w wersji 4.16 lub nowszej.
- GTK 3, Meson, Ninja, gettext, kompilator języka C oraz pliki programistyczne (development files) biblioteki `libxfce4panel-2.0`.
- Polkit oraz `pkexec` do wykonywania operacji zapisu wymagających uprawnień administratora.


##Instalacja

Wykonaj poniższe polecenia w katalogu głównym repozytorium:

```sh
meson setup build --prefix=/usr
meson compile -C build
sudo meson install -C build
xfce4-panel -r
```

##Licencja
GPL-3.0-only. Pełny tekst znajduje się w pliku [LICENSE](LICENSE).

English version: README.en.md.


