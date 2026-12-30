/* wish.c
 * Yksinkertainen Unix-komentotulkki (OSTEP processes-shell).
 * Käyttö: ./wish            vuorovaikutteinen tila, kehote "wish> "
 *         ./wish erä.txt    eräajo, komennot luetaan tiedostosta
 * Sisäiset komennot: exit, cd, path. Lisäksi uudelleenohjaus (>).
 */

#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

#define MAX_ARG 128

// virhetyypit, viesti valitaan taulukosta tulostaVirhe-aliohjelmassa
#define VIRHE_KAYNNISTYS 0
#define VIRHE_ERATIEDOSTO 1
#define VIRHE_EXIT 2
#define VIRHE_CD_ARGUMENTIT 3
#define VIRHE_CD_POLKU 4
#define VIRHE_EI_LOYDY 5
#define VIRHE_OHJAUS 6
#define VIRHE_OHJAUSTIEDOSTO 7
#define VIRHE_PROSESSI 8
#define VIRHE_MUISTI 9

// hakupolun hakemistot linkitettynä listana, Nikula (2021) s. 114-117
typedef struct hakupolku {
    char *pHakemisto;
    struct hakupolku *pSeuraava;
} HAKUPOLKU;

// yksi jäsennelty komento: argumentit ja mahdollinen tulostiedosto
typedef struct komento {
    char *apArgumentit[MAX_ARG + 1];
    int iArgumenttienMaara;
    char *pTulostiedosto;
} KOMENTO;

// aliohjelmien esittelyt käyttöjärjestyksessä
FILE *avaaSyote(int argc, char *argv[]);
void tulostaVirhe(int iTyyppi);
HAKUPOLKU *lisaaHakemistot(HAKUPOLKU *pPolunAlku, char *pHakemisto);
HAKUPOLKU *tyhjennaHakupolku(HAKUPOLKU *pPolunAlku);
void suoritaRivi(char *pRivi);
int jasennaKomento(char *pRivi, KOMENTO *pKomento);
int onSisainenKomento(KOMENTO *pKomento);
void suoritaSisainen(KOMENTO *pKomento);
char *etsiOhjelma(char *pNimi);
void kaynnistaOhjelma(char *pPolku, KOMENTO *pKomento);

HAKUPOLKU *pHakupolku = NULL;

int main(int argc, char *argv[]) {
    FILE *pSyoteVirta;
    char *pLuettuRivi = NULL;
    size_t iKoko = 0;
    int iVuorovaikutteinen = (argc == 1);

    pSyoteVirta = avaaSyote(argc, argv);
    // alussa hakupolussa on vain /bin
    pHakupolku = lisaaHakemistot(pHakupolku, "/bin");

    while (1) {
        if (iVuorovaikutteinen) {
            printf("wish> ");
            fflush(stdout);
        }
        // getline lukee mielivaltaisen pitkän rivin, https://stackoverflow.com/questions/3501338/c-read-file-line-by-line
        if (getline(&pLuettuRivi, &iKoko, pSyoteVirta) == -1) {
            break;
        }
        suoritaRivi(pLuettuRivi);
    }
    // EOF
    free(pLuettuRivi);
    pHakupolku = tyhjennaHakupolku(pHakupolku);
    if (pSyoteVirta != stdin) {
        fclose(pSyoteVirta);
    }
    exit(0);
}

/* Palauttaa syötevirran: stdin tai eräajotiedosto. 
 * Liian monta parametria tai avautumaton tiedosto lopettaa ohjelman koodilla 1.
 * Komentoriviparametrit, Nikula (2021) s. 85-87. */
FILE *avaaSyote(int argc, char *argv[]) {
    FILE *pEratiedosto;

    if (argc > 2) {
        tulostaVirhe(VIRHE_KAYNNISTYS);
        exit(1);
    }
    if (argc == 1) {
        return(stdin);
    }
    // tiedoston avaus ja virheenkäsittely, Nikula (2021) s. 58-60 ja 76
    if ((pEratiedosto = fopen(argv[1], "r")) == NULL) {
        tulostaVirhe(VIRHE_ERATIEDOSTO);
        exit(1);
    }
    return(pEratiedosto);
}

/* Tulostaa virheilmoituksen stderr-virtaan write-kutsulla, kuten tehtävänannossa neuvotaan.
 * Käännettäessä -DVAKIOVIRHE tulostetaan aina pelkkä vakioviesti, jota viralliset testit odottavat. */
void tulostaVirhe(int iTyyppi) {
    char *apViestit[] = {
        "An error has occurred: usage: wish [batch-file]\n",
        "An error has occurred: cannot open batch file\n",
        "An error has occurred: exit takes no arguments\n",
        "An error has occurred: cd takes exactly one argument\n",
        "An error has occurred: cd: cannot change directory\n",
        "An error has occurred: command not found in path\n",
        "An error has occurred: bad redirection\n",
        "An error has occurred: cannot open output file\n",
        "An error has occurred: cannot create process\n",
        "An error has occurred: out of memory\n"
    };
    char aVakioviesti[30] = "An error has occurred\n";
    char *pViesti = apViestit[iTyyppi];

#ifdef VAKIOVIRHE
    pViesti = aVakioviesti;
#else
    (void)aVakioviesti; // estää varoituksen käyttämättömästä muuttujasta
#endif
    write(STDERR_FILENO, pViesti, strlen(pViesti));
}

/* Lisää hakemiston hakupolun loppuun */
HAKUPOLKU *lisaaHakemistot(HAKUPOLKU *pPolunAlku, char *pHakemisto) {
    HAKUPOLKU *pUusi, *pKohta;

    if ((pUusi = (HAKUPOLKU*)malloc(sizeof(HAKUPOLKU))) == NULL ||
        (pUusi->pHakemisto = strdup(pHakemisto)) == NULL) {
        tulostaVirhe(VIRHE_MUISTI);
        exit(1);
    }

    pUusi->pSeuraava = NULL;

    if (pPolunAlku == NULL) {
        return(pUusi);
    }
    pKohta = pPolunAlku;
    while (pKohta->pSeuraava != NULL) {
        pKohta = pKohta->pSeuraava;
    }
    pKohta->pSeuraava = pUusi;
    return(pPolunAlku);
}

/* Vapauttaa hakupolun muistin, Nikula (2021) s. 116 */
HAKUPOLKU *tyhjennaHakupolku(HAKUPOLKU *pPolunAlku) {
    HAKUPOLKU *pKohta = pPolunAlku;

    while (pKohta != NULL) {
        pPolunAlku = pKohta->pSeuraava;
        free(pKohta->pHakemisto);
        free(pKohta);
        pKohta = pPolunAlku;
    }
    return(NULL);
}

/* Jäsentää rivin ja suorittaa sen sisäisenä komentona tai ohjelmana */
void suoritaRivi(char *pRivi) {
    KOMENTO komento;
    char *pPolku;

    // tyhjä rivi tai syntaksivirhe: ei tehdä mitään
    if (jasennaKomento(pRivi, &komento) != 1) {
        return;
    }
    if (onSisainenKomento(&komento)) {
        suoritaSisainen(&komento);
        return;
    }
    if ((pPolku = etsiOhjelma(komento.apArgumentit[0])) == NULL) {
        tulostaVirhe(VIRHE_EI_LOYDY);
        return;
    }
    kaynnistaOhjelma(pPolku, &komento);
    free(pPolku);
}

/* Jäsentää rivin argumenteiksi ja tulostetiedostoksi.
 * Palauttaa 1 = komento, 0 = tyhjä rivi, -1 = syntaksivirhe. */
int jasennaKomento(char *pRivi, KOMENTO *pKomento) {
    char *pOhjaus, *pSana, *pTila;
    int iTiedostoja = 0;

    pKomento->iArgumenttienMaara = 0;
    pKomento->pTulostiedosto = NULL;

    // '>' etsitään strchr:llä, joten välilyöntejä sen ympärillä ei tarvita.
    // Rivi katkaistaan siihen ja loppuosasta tulee tiedostonimi
    if ((pOhjaus = strchr(pRivi, '>')) != NULL) {
        *pOhjaus = '\0';
        pOhjaus++;
        if (strchr(pOhjaus, '>') != NULL) {
            tulostaVirhe(VIRHE_OHJAUS);
            return(-1);
        }
        for (pSana = strtok_r(pOhjaus, " \t\n", &pTila); pSana != NULL;
             pSana = strtok_r(NULL, " \t\n", &pTila)) {
            pKomento->pTulostiedosto = pSana;
            iTiedostoja++;
        }
    }

    // strtok_r pilkkoo sanoiksi välilyöntien ja sarkainten kohdalta
    // Nikula (2021) s. 103-104 ja https://stackoverflow.com/questions/3889992/how-does-strtok-split-the-string-into-tokens-in-c
    for (pSana = strtok_r(pRivi, " \t\n", &pTila); pSana != NULL;
         pSana = strtok_r(NULL, " \t\n", &pTila)) {
        if (pKomento->iArgumenttienMaara < MAX_ARG) {
            pKomento->apArgumentit[pKomento->iArgumenttienMaara++] = pSana;
        }
    }
    pKomento->apArgumentit[pKomento->iArgumenttienMaara] = NULL;

    if (pOhjaus == NULL) {
        return(pKomento->iArgumenttienMaara > 0 ? 1 : 0);
    }
    // uudelleenohjauksessa pitää olla komento ja tarkalleen yksi tiedosto
    if (iTiedostoja != 1 || pKomento->iArgumenttienMaara == 0) {
        tulostaVirhe(VIRHE_OHJAUS);
        return(-1);
    }
    return(1);
}

/* Palauttaa 1, jos komento on exit, cd tai path */
int onSisainenKomento(KOMENTO *pKomento) {
    char *pNimi = pKomento->apArgumentit[0];

    return(strcmp(pNimi, "exit") == 0 || strcmp(pNimi, "cd") == 0 || strcmp(pNimi, "path") == 0);
}

/* Suorittaa sisäisen komennon tulkin omassa prosessissa */
void suoritaSisainen(KOMENTO *pKomento) {
    char *pNimi = pKomento->apArgumentit[0];
    int iIndeksi;

    if (strcmp(pNimi, "exit") == 0) {
        if (pKomento->iArgumenttienMaara > 1) {
            tulostaVirhe(VIRHE_EXIT);
            return;
        }
        exit(0);
    } else if (strcmp(pNimi, "cd") == 0) {
        if (pKomento->iArgumenttienMaara != 2) {
            tulostaVirhe(VIRHE_CD_ARGUMENTIT);
        } else if (chdir(pKomento->apArgumentit[1]) != 0) {
            tulostaVirhe(VIRHE_CD_POLKU);
        }
    } else {
        // path korvaa aina vanhan hakupolun
        pHakupolku = tyhjennaHakupolku(pHakupolku);
        for (iIndeksi = 1; iIndeksi < pKomento->iArgumenttienMaara; iIndeksi++) {
            pHakupolku = lisaaHakemistot(pHakupolku, pKomento->apArgumentit[iIndeksi]);
        }
    }
}

/* Etsii ohjelman hakupolun hakemistoista access()-kutsulla.
 * Palauttaa varatun polun tai NULL, jos ohjelmaa ei löydy. */
char *etsiOhjelma(char *pNimi) {
    HAKUPOLKU *pKohta;
    char *pKokoPolku;

    for (pKohta = pHakupolku; pKohta != NULL; pKohta = pKohta->pSeuraava) {
        if (asprintf(&pKokoPolku, "%s/%s", pKohta->pHakemisto, pNimi) == -1) {
            tulostaVirhe(VIRHE_MUISTI);
            exit(1);
        }
        if (access(pKokoPolku, X_OK) == 0) {
            return(pKokoPolku);
        }
        free(pKokoPolku);
    }
    return(NULL);
}

/* Luo lapsiprosessin fork():lla, ajaa siinä ohjelman execv():llä
 * ja odottaa sen päättymistä, OSTEP luku 5 (Process API). */
void kaynnistaOhjelma(char *pPolku, KOMENTO *pKomento) {
    pid_t iProsessi;
    int iTiedosto;

    if ((iProsessi = fork()) == -1) {
        tulostaVirhe(VIRHE_PROSESSI);
        return;
    }
    if (iProsessi > 0) {
        waitpid(iProsessi, NULL, 0);
        return;
    }

    // lapsiprosessi: stdout ja stderr tiedostoon dup2:lla, ks. https://stackoverflow.com/questions/2605130/redirecting-exec-output-to-a-buffer-or-file
    if (pKomento->pTulostiedosto != NULL) {
        iTiedosto = open(pKomento->pTulostiedosto, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (iTiedosto < 0) {
            tulostaVirhe(VIRHE_OHJAUSTIEDOSTO);
            exit(1);
        }
        dup2(iTiedosto, STDOUT_FILENO);
        dup2(iTiedosto, STDERR_FILENO);
        close(iTiedosto);
    }
    execv(pPolku, pKomento->apArgumentit);
    // execv palaa vain virhetilanteessa
    tulostaVirhe(VIRHE_PROSESSI);
    exit(1);
}
