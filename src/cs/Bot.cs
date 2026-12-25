// Jugador automatico de prueba: recorre el juego entero pulsando botones para cazar fallos. Solo actua si botones.txt lo pide.
using CombatEnums;
using UnityEngine;
using UnlocksID;

namespace Vita
{
    public static class Bot
    {
        static string antes = "";
        static int jugadas, salas, quieto, vuelta = -2, ultima = -1;
        static readonly int[] Pelea = { 9, 10, 11, 3, 2, 2, 1, 0, 0, 0, 6, 7, 10, 11 };
        static readonly int[] Fuera = { 0, 0, 0, 6, 7, 4, 5, 10, 11, 0 };

        // modo = semilla + 1000 * opciones; opciones = 100 deprisa o 200 surtido (prueba una a una todas las fichas, efectos, habilidades y pociones) o 300 bestiario (hace salir uno a uno los enemigos normales, sin tocar las fichas) o 400 jefes (salta de sala de jefe en sala de jefe, 40 turnos con cada uno) + 10 * heroe + dia: con heroe o dia abre todo y cada partida pasa al siguiente.
        // Devuelve el control que hay que pulsar (+100 = pulsacion larga; 0 X, 1 circulo, 2 cuadrado, 3 triangulo, 4-7 cruceta, 10 y 11 moverse, 13 mapa) o -1.
        public static int Paso(int azar, int modo)
        {
            int op = modo / 1000, heroe = op / 10 % 10, dia = op % 10; bool deprisa = op / 100 == 1 || op / 100 == 4, surtido = op / 100 == 2, bestias = op / 100 == 3, jefes = op / 100 == 4;
            CombatSceneManager e = CombatSceneManager.Instance;
            CombatManager c = CombatManager.Instance;
            if (e == null || c == null || e.Room == null || Progression.Instance == null || Progression.Instance.CurrentLocation == null) { Avisa("fuera de la partida"); return azar % 3 == 0 ? 0 : -1; }
            Avisa(Progression.Instance.CurrentLocation.locationEnum + " " + e.Room.GetType().Name + " " + e.CurrentMode + " dia " + Globals.Day + " vivo " + e.HeroIsAlive);
            if (!e.HeroIsAlive) return azar % 8 == 0 ? (azar / 8 % 2 == 0 ? 103 : 101) : -1;
            if (Globals.Coins < 50) Globals.Coins += 100;
            if (e.Room is CampRoom && e.CurrentMode == CombatSceneManager.Mode.transition) return -1;
            if (e.Room is CampRoom camp && heroe + dia > 0 && vuelta != ultima)
            {
                HeroSelection h = camp.HeroSelection; int n = System.Math.Max(ultima + 1, 0);
                if (ultima < 0 && !UnlocksManager.Instance.Unlocked(UnlockID.q_shogun_defeated)) { UnlocksManager.Instance.UnlockEverything(); }
                int quiero = (heroe + n) % h.heroes.Length, d = (System.Math.Max(dia, 1) - 1 + n) % 7 + 1;
                if (Globals.Hero.HeroEnum != h.heroes[quiero].HeroEnum) { h.HeroIndexUpdate(1); return -1; }
                if (Globals.Day != d) { h.UpdateDay(Globals.Day < d ? 1 : -1); return -1; }
                Debug.Log("BOT elige " + Globals.Hero.HeroEnum + " dia " + Globals.Day); ultima = n; vuelta = n; return -1;
            }
            if (!(e.Room is CampRoom) && ultima >= 0) vuelta = -1;
            if (e.Room is CampRoom) return azar % 3 == 0 ? 102 : azar % 4 == 0 ? Fuera[azar / 7 % Fuera.Length] : azar % 9 == 0 ? 10 : 11;
            if (c.CombatInProgress)
            {
                if (c.TurnInProgress)
                {
                    if (surtido || bestias || jefes) foreach (Agent a in c.Agents) if (a != null && a.TileInProgress != null && a.TileInProgress != usada) { usada = a.TileInProgress; if (a is Enemy x) Debug.Log("BOT ataca " + x.EnemyEnum + " " + usada.Attack.AttackEnum); Debug.Log("BOT usa " + a.TileInProgress.Attack.AttackEnum + " " + a.TileInProgress.Attack.AttackEffect + (a is Hero ? " heroe" : " enemigo")); }
                    if (++quieto == 100) { Debug.Log("BOT atascado: accion " + Globals.Hero.Action + " espera " + c.SomethingInProgress + " extra " + c.extraWaitTimer); foreach (Agent a in c.Agents) Debug.Log("BOT  " + a.name + " ataca " + a.AttackInProgress + " mueve " + a.ActionInProgress); }
                    return -1;
                }
                quieto = 0;
                if ((modo & 2) == 0 || Globals.Hero.AgentStats.HP <= 3) Globals.Hero.FullHeal();
                bool hayJefe = false; if (jefes) foreach (Enemy x in c.Enemies) hayJefe |= x is Boss;
                if (++jugadas % (hayJefe ? 40 : deprisa ? 4 : (modo & 1) != 0 ? 40 : 12) == 0) { c.KillEnemies(); c.TriggerTurn(ActionEnum.Wait); return -1; }
                if (jefes && e.Room is WaveRoom && Progression.Instance.CurrentLocation != saltado) SaltaAJefe(modo % 1000);
                if (surtido) Surtido(modo % 1000);
                if (bestias) Bestia(e.Room, c, modo % 1000);
                return Pelea[azar % Pelea.Length];
            }
            return azar / 11 % 5 == 0 ? 100 + azar % 4 : Fuera[azar % Fuera.Length];
        }
        static int destino = -1; static Location saltado;
        // Hace que la sala siguiente sea la del proximo jefe de la lista.
        static void SaltaAJefe(int semilla)
        {
            var v = new System.Collections.Generic.List<Location>(); var sala = new System.Collections.Generic.List<int>();
            foreach (MapLocation m in Progression.Instance.map.MapLocations)
                if (m.location != null && !(m.location is ShopLocation))
                    for (int i = 0; i < m.location.NRooms; i++)
                    {
                        string n = null; for (int k = 0; k < m.location.NVariantsForRoom(i); k++) if (m.location.GetRoom(i, k) is BossRoom b) n += " " + (b.bossPrefab == null ? "?" : b.bossPrefab.EnemyEnum.ToString());
                        if (n == null) continue;
                        if (destino < 0) Debug.Log("BOT lista " + m.location.locationEnum + n);
                        v.Add(m.location); sala.Add(i);
                    }
            if (v.Count == 0) return;
            if (destino < 0) destino = semilla;
            int d = destino++ % v.Count; saltado = v[d]; Debug.Log("BOT salta a " + saltado.locationEnum);
            Progression.Instance.InitializeLocation(saltado); for (int i = 0; i < sala[d] - 1; i++) Progression.Instance.Next();
        }
        static int bestia = -1;
        // Con uno o dos enemigos en la sala, anade el siguiente de la lista en una casilla libre (los jefes salen solos en su sala).
        static void Bestia(Room sala, CombatManager c, int semilla)
        {
            if (sala is TutorialRoom || c.Enemies.Count == 0 || c.Enemies.Count > 3) return;
            var v = (AgentEnums.EnemyEnum[])System.Enum.GetValues(typeof(AgentEnums.EnemyEnum)); if (bestia < 0) bestia = semilla * 7;
            AgentEnums.EnemyEnum q; do q = v[bestia++ % v.Length]; while ((int)q >= 100 || q == AgentEnums.EnemyEnum.Swapper && !(sala is BossRoom) || !AgentsFactory.Instance.EnemiesPrefabs.ContainsKey(q));
            foreach (Cell l in sala.Grid.Cells) if (l.Agent == null)
            {
                Debug.Log("BOT aparece " + q); Enemy n = AgentsFactory.Instance.InstantiateEnemy(q, sala.transform);
                sala.AddEnemy(n, l); return;
            }
        }
        static int ficha = -1, habil, pocion, efecto;
        static void Surtido(int semilla)
        {
            var todas = UnlocksManager.Instance.GetUnlockedTiles(); if (ficha < 0) ficha = habil = pocion = efecto = semilla * 11;
            string cola = ""; foreach (TileContainer k in Globals.Hero.AttackQueue.containers) if (k.HasTile) cola += " " + k.Tile.Attack.AttackEnum + "/" + k.Tile.Attack.AttackEffect; if (cola != colaAntes) { colaAntes = cola; if (cola != "") Debug.Log("BOT cola" + cola); }
            if (jugadas % 5 == 0)
                foreach (Tile t in TilesManager.Instance.Deck)
                {
                    if (!(t.TileContainer is HandTileContainer) || t.Attack.AttackEnum == ultimaFicha || t.TileContainer == (object)TilesManager.Instance.hand.SelectedTarget || Globals.Hero.ActionInProgress) continue;
                    TileContainer c = t.TileContainer; c.RemoveTile(); TilesManager.Instance.Deck.Remove(t); t.gameObject.SetActive(false);
                    ultimaFicha = todas[ficha++ % todas.Count]; var ef = (TileEnums.AttackEffectEnum)(efecto++ % 7);
                    Debug.Log("BOT da " + ultimaFicha + " " + ef);
                    Tile n = TilesFactory.Instance.Create(ultimaFicha, 3); if (System.Array.IndexOf(n.Attack.CompatibleEffects, ef) >= 0) n.Attack.AttackEffect = ef; TilesManager.Instance.TakeTile(n); break;
                }
            if (jugadas % 9 == 0)
            {
                var v = (SkillEnums.SkillEnum[])System.Enum.GetValues(typeof(SkillEnums.SkillEnum)); var h = v[habil++ % v.Length];
                if (!SkillsManager.Instance.HasSkill(h)) { Debug.Log("BOT da " + h); SkillsManager.Instance.PickUpListOfSkills(new System.Collections.Generic.List<SkillEnums.SkillEnum> { h }, new System.Collections.Generic.List<int> { 1 }); }
            }
            if (jugadas % 7 == 0 && PotionsManager.Instance.CanPickUpPotion) { var p = (PotionsManager.PotionEnum)(pocion++ % 8); Debug.Log("BOT da " + p); PotionsManager.Instance.TakePotion(p); }
        }
        static TileEnums.AttackEnum ultimaFicha; static Tile usada; static string colaAntes = "";
        static void Avisa(string s) { if (s != antes) { antes = s; Debug.Log("BOT " + ++salas + ": " + s); } }
    }
}
