Theme for USBLoader GX v3.0

Si vous n'avez pas la v3.0: http://usbloader-gui.googlecode.com/files/USBLoaderGX_v3.0_IOS249.dol (renommer en boot.dol et placer dans SD:\apps\usbloader_gx\)


Conçu spécialement pour les TV cathodiques, qui rognent souvent pas mal les bordures,
 mais convient aussi, bien sûr, pour tous les téléviseurs.


Pour une utilisation optimale et en fonction les téléviseurs, voici les réglages à procéder:


dans Paramètres/Configuration GUI (Settings/GUI settings):
-- régler Overscan X, qui réduit ou agrandi l'image sur les bords gauche et droite (horizontale)
          en moyenne -10 ou -11, ma TV donne une bonne image à -24...
-- régler Overscan Y, qui réduit ou agrandi l'image sur les bords haut et bas (verticale)
          en moyenne -10, ma TV donne une bonne image ici à -9


dans Paramètres/Paramètres des Bannières (Settins/Banner Animation Settings):
-- régler Projection image X et Y (OffsetX/Y) qui est plus précisément le centrage de l'image sur le téléviseur
          X pour le centrage horizontal (ma Tv est ok à 1)
          Y pour le centrage vertical (ma Tv est ok à 0)

-- régler Projection image Largeur (Width)
          Normalement, reporter le chiffre que vous avez trouvé en Overscan X au tout début, additionné à 640
          (Dans mon cas, pour exemple, 640 + 24 = 664) et affiner si besoin.
-- régler Projection image Hauteur (Height)
          Normalement, reporter le chiffre que vous avez trouvé en Overscan Y au tout début, additionné à 480
          (Dans mon cas, pour exemple, 480 + 9 = 489) et affiner si besoin.


Réglage de la police d'écriture de ce thème: 
-- régler Paramètres/Paramètres GUI/"Échelle de la police" à 0.95

Si vous voulez utiliser la "Police d'écriture système" de la Wii: (ATTENTION, peut poser problème sur certaines Wii! Si tel est le cas, effacer SD:\apps\usbloader_gx\GXGlobal.cfg)
-- activer l'option dans Paramètres/Paramètres GUI
-- renommer le font.ttf (en fontBAK.ttf par exemple)
-- régler Paramètres/Paramètres GUI/"Échelle de la police" à 0.77


Enjoy
