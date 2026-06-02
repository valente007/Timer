#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <avr/sleep.h>

// --- Broches Écran et Bouton ---
#define TFT_CS    10
#define TFT_DC     9
#define TFT_RST    8
#define TFT_BLK    7  // Rétroéclairage
#define withSerial true
const int PIN_BOUTON = 2;

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);

// --- Variables du Chrono ---
bool chronoActif = false;
unsigned long tempsChrono = 0;       // Temps total écoulé (en ms)
unsigned long tempsDepart = 0;       // Repère de lancement
unsigned long tempsDerniereAction = 0; // Pour la veille automatique (5 min)

unsigned long tempsAppui = 0;        // Pour mesurer les 3 secondes du Reset
bool boutonPresse = false;


// Variables pour l'animation du café (à mettre en haut du fichier)
unsigned long dernierTempsAnimation = 0;
int phaseAnimation = 0;

// --- Prototypes des fonctions ---
void afficherTemps();
void mettreEnVeille();
void reveil();
void animerCafe(unsigned long maintenant);
void dessinerIconePlay();
void dessinerIconePause();

void setup() {
  if (withSerial){
    Serial.begin(9600);
  }
  pinMode(PIN_BOUTON, INPUT_PULLUP);
  pinMode(TFT_BLK, OUTPUT);
  digitalWrite(TFT_BLK, LOW); // Allume l'écran

  tft.init(76, 284); // Initialisation du ST7789 (taille de l'écran)
  // Ajoute cette ligne pour corriger l'inversion noir/blanc et couleurs
  tft.invertDisplay(false);
  tft.setRotation(1); // Aligne l'écran à l'horizontale
  tft.fillScreen(ST77XX_BLACK);
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK); // Écrit en blanc sur fond noir
  tft.setTextSize(4); // Gros texte

  dessinerIconePlay();
  afficherTemps();

  Serial.println("Chronomètre prêt. Appuyez sur le bouton pour démarrer.");

}

void loop() {
  unsigned long maintenant = millis();
  int etatBouton = digitalRead(PIN_BOUTON);
  unsigned long lastDebounceTime = 0;  // Enregistre le moment du dernier appui valide
  const unsigned long debounceDelay = 500; // Temps d'anti-rebond en millisecondes

  // 1. SI LE CHRONO TOURNE : on calcule le temps écoulé
  if (chronoActif) {
    tempsChrono = maintenant - tempsDepart;
    afficherTemps();
    animerCafe(maintenant);
  }


  // 2. GESTION DU BOUTON (Appui, Relâchement et Reset 3s)
  if (etatBouton == LOW) { // Bouton enfoncé
    if ((millis() - lastDebounceTime) > debounceDelay) {
      if (!boutonPresse) {
        boutonPresse = true;
        tempsAppui = maintenant;
        tempsDerniereAction = maintenant; // Reset le compteur de veille
      }
      
      // Si on maintient plus de 3 secondes -> RESET
      if (boutonPresse && (maintenant - tempsAppui >= 3000) && tempsChrono > 0) {
        chronoActif = false;
        tempsChrono = 0;
        afficherTemps();
        
        // Nettoyage de l'écran pour le reset
        tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
        tft.fillRect(242, 10, 2, 40, ST77XX_BLACK); // Efface le jet de café
        dessinerIconePlay();
        afficherTemps();

        while(digitalRead(PIN_BOUTON) == LOW); // Attend qu'on lâche le bouton
        boutonPresse = false;
      }
    lastDebounceTime = millis();
    }
  } 
  else { // Bouton relâché
    if (boutonPresse) { 
      boutonPresse = false;
      tempsDerniereAction = maintenant;

      // Appui court : Marche / Arrêt
      if (!chronoActif) {
        chronoActif = true;
        tempsDepart = maintenant - tempsChrono; // Reprend là où il s'était arrêté
        tft.setTextColor(ST77XX_ORANGE, ST77XX_BLACK); // Texte orange quand ça tourne
        dessinerIconePause();
      } else {
        chronoActif = false; // Pause
        tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK); // Texte blanc à l'arrêt
        afficherTemps(); // Force la mise à jour de la couleur
        dessinerIconePlay();
      }
    }
  }

  // 3. MISE EN VEILLE AUTOMATIQUE (5 minutes d'inactivité)
  if (!chronoActif && (maintenant - tempsDerniereAction >= 2UL * 60UL * 1000UL)) {
    mettreEnVeille();
  }
  
  if (withSerial) {
    Serial.println("Temps inactif : " + String((maintenant - tempsDerniereAction) / 1000) + "s");
  }
}

// --- AFFICHAGE SUR L'ÉCRAN ---
void afficherTemps() {
  unsigned long secondesTotales = tempsChrono / 1000;
  int minutes = secondesTotales / 60;
  int secondes = secondesTotales % 60;

  tft.setCursor(90, 22); // Position du texte sur l'écran

  // Affichage des Minutes (avec un 0 devant si < 10)
  if (minutes < 10) tft.print("0");
  tft.print(minutes);
  
  tft.print(":");
  
  // Affichage des Secondes (avec un 0 devant si < 10)
  if (secondes < 10) tft.print("0");
  tft.print(secondes);

  if (withSerial) {
    Serial.println("Temps affiché : " + String(minutes) + ":" + String(secondes));
  }
}

// --- GESTION DU SOMMEIL ---
void mettreEnVeille() {

  if (withSerial) {
    Serial.println("Mise en veille... Appuyez sur le bouton pour réveiller.");
  }

  digitalWrite(TFT_BLK, HIGH); // Éteint la lumière de l'écran
  tft.enableDisplay(false);   // Coupe l'affichage du ST7789

  // Attache l'interruption sur la broche D2 (quand le bouton passe à la masse)
  attachInterrupt(digitalPinToInterrupt(PIN_BOUTON), reveil, FALLING);
  
  set_sleep_mode(SLEEP_MODE_PWR_DOWN); // Mode sommeil profond
  sleep_enable();
  sleep_mode();                        // L'Arduino dort ici...

  // --- LE PROGRAMME REPREND ICI AU CLIC SUR LE BOUTON ---
  sleep_disable();
  detachInterrupt(digitalPinToInterrupt(PIN_BOUTON));

  tft.enableDisplay(true);    // Réveille l'écran
  digitalWrite(TFT_BLK, LOW); // Rallume la lumière
  if (withSerial) {
    Serial.println("Réveil...");
  }
  dessinerIconePlay();
  tft.setTextColor(ST77XX_WHITE, ST77XX_BLACK);
  afficherTemps();
  tempsDerniereAction = millis();
  tempsDepart = millis() - tempsChrono; // Recale le chrono pour éviter le saut de temps
}

void reveil() {
  // Optionnel mais requis pour réveiller le Nano
}


void animerCafe(unsigned long maintenant) {
  if (maintenant - dernierTempsAnimation >= 250) {
    dernierTempsAnimation = maintenant;
    phaseAnimation = (phaseAnimation + 1) % 3;

    // --- POSITION EN MODE PAYSAGE ---
    int tasseX = 230; // Tout à droite
    int tasseY = 50;  // Posée en bas de l'écran (76 - 20px de tasse - 6px marge)

    // Dessin de la tasse (Fixe)
    tft.drawRect(tasseX, tasseY, 26, 20, ST77XX_WHITE);
    tft.drawRect(tasseX + 26, tasseY + 4, 6, 12, ST77XX_WHITE); // L'anse

    // --- LE JET DE CAFÉ VERTICAL ---
    int jetX = tasseX + 12;
    int jetYDepart = 10; // Commence près du haut de l'écran
    int jetHauteur = 40; // Descend de 40 pixels pour atteindre la tasse
    int jetLargeur = 2;

    // Efface l'ancien jet
    tft.fillRect(jetX, jetYDepart, jetLargeur, jetHauteur, ST77XX_BLACK);

    // Dessine le jet animé selon la phase
    switch (phaseAnimation) {
      case 0:
        // Continu
        tft.fillRect(jetX, jetYDepart, jetLargeur, jetHauteur - 2, ST77XX_ORANGE);
        break;
        
      case 1:
        // Pointillés style 1
        tft.fillRect(jetX, jetYDepart, jetLargeur, 15, ST77XX_ORANGE);
        tft.fillRect(jetX, jetYDepart + 25, jetLargeur, 13, ST77XX_ORANGE);
        break;
        
      case 2:
        // Pointillés style 2
        tft.fillRect(jetX, jetYDepart + 10, jetLargeur, 20, ST77XX_ORANGE);
        break;
    }
  }
}

void dessinerIconePlay() {
  int x = 20;
  int y = 25;
  
  // Efface la zone de l'icône (un carré de 30x30)
  tft.fillRect(x, y, 30, 30, ST77XX_BLACK);
  
  // fillTriangle(x1, y1, x2, y2, x3, y3, couleur)
  // Pointe vers la droite : base verticale à gauche, pointe à droite
  tft.fillTriangle(x, y, x, y + 26, x + 22, y + 13, ST77XX_GREEN);
}

void dessinerIconePause() {
  int x = 20;
  int y = 25;
  
  tft.fillRect(x, y, 30, 30, ST77XX_BLACK);
  
  // Deux barres verticales de 8px de large
  tft.fillRect(x, y, 8, 26, ST77XX_ORANGE);
  tft.fillRect(x + 14, y, 8, 26, ST77XX_ORANGE);
}