# AutoGD v2 (Geode, GD 2.2091)

Auto jugador que predice el futuro del cubo y decide cuando pulsar. Incluye interfaz con pestanas y macros.

## Como usarlo
1. Boton **Auto** en el menu principal (abajo a la izquierda) o en el menu de pausa de un nivel.
2. Pestana **Auto**: activa "Auto jugador", entra a un nivel y dale play. El bot toma el control (tus toques en la partida se ignoran mientras juega).
3. Con "Mostrar trayectoria" ves la ruta prevista: verde = hay ruta segura, rojo = no la encuentra; punto amarillo = donde pulsara.
4. Pestana **Macro** (solo desde el menu de pausa): Grabar / Reproducir / Parar. Si grabas con el auto jugador activo, genera una macro con lo que haga el bot.
5. Pestana **Calibrar**: gravedad, salto, orbes, pads, hitbox contra peligros, presupuesto de calculo y velocidad del juego.

En PC tambien: F6 grabar, F7 reproducir, F8 auto jugador on/off, F9 parar.

## Como funciona
Cada fotograma el mod lee tu posicion y velocidad reales, simula ~1.2 s hacia delante con una fisica propia del cubo (suelo, bloques, picos, orbes amarilla/rosa/roja/azul/verde, pads, portales de gravedad) y busca por profundidad la pulsacion mas tardia que sobrevive, incluyendo cadenas orbe -> salto. Si pulsar una orbe lleva a una ruta segura y no pulsar no, pulsa.

## Limites (importante)
- Solo cubo con gravedad normal o invertida. En nave, bola, ufo, wave, robot, spider, swing o dual, el bot se aparta y juegas tu.
- No entiende rampas, triggers de movimiento, orbes de dash/spider/negra ni portales de velocidad (la velocidad si se mide en vivo).
- Las fuerzas de orbes y pads son estimaciones. Si falla en orbes, ajusta "Orbes" y "Pads" en Calibrar.
- La fisica es un modelo propio, no el motor del juego, asi que en niveles complejos puede fallar.

## Estado de pruebas
- La logica del simulador y el planificador se probo aparte contra su propio modelo (picos, triple, escalera, plataforma, cuadruple con orbe, etc.).
- NO se compilo contra Geode ni se probo en un iPhone. Los nombres de funciones y campos se comprobaron contra los bindings de 2.2081, pero si el compilador marca algo, hay que ajustarlo.

## Compilar sin instalar nada
1. Sube esta carpeta a tu repositorio de GitHub (`mod.json` ya viene con tu nombre).
2. En Actions corre el workflow (incluye iOS) y deja el `.geode` en los artefactos.
3. Instala el `.geode` de iOS en tu Geode.
