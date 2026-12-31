# wish – yksinkertainen komentotulkki

Ratkaisu OSTEP-projektiin [processes-shell](https://github.com/remzi-arpacidusseau/ostep-projects/tree/master/processes-shell).

## Käyttö

| Komento | Tila |
|---|---|
| `./wish` | vuorovaikutteinen tila, kehote `wish> ` |
| `./wish batch.txt` | eräajo: komennot luetaan tiedostosta, ei kehotetta |

## Kääntäminen

```bash
gcc -o wish wish.c -Wall -Werror
```

## Testaus

Viralliset testit odottavat pelkkää viestiä `An error has occurred`, joten
testejä varten ohjelma käännetään valitsimella `-DVAKIOVIRHE`:

```bash
gcc -o wish wish.c -Wall -Werror -DVAKIOVIRHE
```

```bash
./test-wish.sh -c
```

Käännä lopuksi tavallinen versio uudelleen, jotta tarkentavat virheilmoitukset ovat käytössä.

Virallisista testeistä 16/22 menee läpi. Hylätyt testit 16–20 ja 22
testaavat rinnakkaisia komentoja, joita ei toteutettu.

## Toiminnot

- **Komennot ja argumentit:** rivi pilkotaan sanoiksi (`strtok_r`), ohjelma
  etsitään hakupolusta (`access`) ja ajetaan lapsiprosessissa (`fork`,
  `execv`, `waitpid`).
- **Sisäiset komennot:**
  - `exit` lopettaa tulkin
  - `cd hakemisto` vaihtaa hakemistoa
  - `path [hakemisto ...]` korvaa hakupolun. Alussa hakupolussa on `/bin`.
- **Uudelleenohjaus:** `komento > tiedosto` ohjaa stdoutin ja stderrin
  tiedostoon. Olemassa oleva tiedosto tyhjennetään. Välilyöntejä `>`-merkin
  ympärillä ei tarvita.

**Ei toteutettu:** rinnakkaiset komennot (`cmd1 & cmd2`).

| Aliohjelma | Tehtävä |
|---|---|
| `avaaSyote` | valitsee syötteen (stdin tai eräajotiedosto) |
| `tulostaVirhe` | tulostaa virhetyypin viestin stderr-virtaan |
| `lisaaHakemistot`, `tyhjennaHakupolku` | hakupolku linkitettynä listana |
| `suoritaRivi` | jäsentää ja suorittaa rivin |
| `jasennaKomento` | pilkkoo argumentit ja tarkistaa uudelleenohjauksen |
| `onSisainenKomento`, `suoritaSisainen` | `exit`, `cd` ja `path` |
| `etsiOhjelma` | etsii ohjelman hakupolusta |
| `kaynnistaOhjelma` | `fork`, `dup2`, `execv` ja `waitpid` |

## Virheilmoitukset

Kaikki virheet tulostetaan stderr-virtaan. Jokaisella virhetyypillä on oma viestinsä.

| Tilanne | Viesti |
|---|---|
| liikaa parametreja (lopettaa, paluuarvo 1) | `An error has occurred: usage: wish [batch-file]` |
| eräajotiedostoa ei voi avata (lopettaa, paluuarvo 1) | `An error has occurred: cannot open batch file` |
| `exit` argumentilla | `An error has occurred: exit takes no arguments` |
| `cd` väärällä argumenttimäärällä | `An error has occurred: cd takes exactly one argument` |
| `cd` olemattomaan hakemistoon | `An error has occurred: cd: cannot change directory` |
| komentoa ei löydy | `An error has occurred: command not found in path` |
| virheellinen `>` | `An error has occurred: bad redirection` |
| tulostetiedostoa ei voi avata | `An error has occurred: cannot open output file` |
| prosessin luonti epäonnistuu | `An error has occurred: cannot create process` |
| muisti loppuu | `An error has occurred: out of memory` |

## Lähteet

- OSTEP projects: <https://github.com/remzi-arpacidusseau/ostep-projects>
- Arpaci-Dusseau & Arpaci-Dusseau. *Operating Systems: Three Easy Pieces*, luku 5 (Process API).
- Nikula, U. (2021). *C-ohjelmointiopas*, versio 2.1. LUT-yliopisto.
- Kasurinen, J. (2024). *Tietokoneet ja käyttöjärjestelmät*.
- Stack Overflow:
  - <https://stackoverflow.com/questions/3501338/c-read-file-line-by-line>
  - <https://stackoverflow.com/questions/3889992/how-does-strtok-split-the-string-into-tokens-in-c>
  - <https://stackoverflow.com/questions/2605130/redirecting-exec-output-to-a-buffer-or-file>
