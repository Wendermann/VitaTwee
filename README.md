# VitaTwee

Nieoficjalny homebrew klient X/Twittera na PlayStation Vita i PS TV, napisany w C++17 z użyciem VitaSDK.

## Funkcje

- wiele kont i przełączanie między nimi,
- logowanie OAuth 2.0 Authorization Code z PKCE,
- odświeżanie access tokenów,
- przeglądanie osi czasu „Obserwowanych”,
- interfejs inspirowany Material 3 Expressive.

Algorytmiczny feed „For You” nie jest dostępny przez oficjalne API X i nie jest implementowany.

## Konfiguracja X

1. Utwórz aplikację w [X Developer Console](https://developer.x.com/).
2. Włącz OAuth 2.0 dla klienta publicznego i dodaj callback:

   ```text
   http://127.0.0.1:8080/callback
   ```

3. Wymagane zakresy to `tweet.read`, `users.read` i `offline.access`.
4. Skopiuj Client ID i utwórz na Vicie plik `ux0:data/vitatwee/config.json`:

   ```json
   {
     "client_id": "YOUR_OAUTH_CLIENT_ID",
     "redirect_uri": "http://127.0.0.1:8080/callback"
   }
   ```

Przykład znajduje się w `config.example.json`. Podczas logowania hasło i kod TOTP wpisujesz wyłącznie na stronie logowania X. VitaTwee nie przechwytuje tych danych.

## Build VPK

```bash
export VITASDK=/path/to/vitasdk
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
cmake --build build -j
```

Wynik: `build/VitaTwee.vpk`. Zainstaluj go na przerobionej konsoli za pomocą VitaShell.

## Sterowanie

- Krzyżyk: dodaj konto na ekranie startowym lub odśwież oś czasu.
- Select: dodaj kolejne konto.
- Trójkąt: odśwież.
- Kwadrat / R1: następne konto.
- L1: poprzednie konto.
- D-pad i lewy stick: przewijanie.
- Kółko: wstecz lub wyjście.
- Start: wyjście.

## Testy

```bash
cmake -S tests -B /tmp/vitatwee-tests
cmake --build /tmp/vitatwee-tests
ctest --test-dir /tmp/vitatwee-tests --output-on-failure
```

## Bezpieczeństwo

Kod nie zawiera zahardkodowanych sekretów i nie wyłącza weryfikacji TLS. Tokeny są zapisywane w `ux0:data/vitatwee/accounts.json` z uprawnieniami `0600`, ale nadal są danymi wrażliwymi. Nie udostępniaj tego pliku ani konfiguracji z Client ID osobom trzecim.

Font Roboto jest dystrybuowany na licencji Apache 2.0; tekst licencji znajduje się w `assets/FONT-LICENSE.txt`. Bundel certyfikatów CA pochodzi z pakietu `ca-certificates`; jego informacje licencyjne znajdują się w `assets/CA-LICENSE.txt`.
