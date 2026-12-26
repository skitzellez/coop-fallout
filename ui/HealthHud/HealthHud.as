package
{
	import f4mp.ui.Style;

	import flash.display.Graphics;
	import flash.display.MovieClip;
	import flash.display.Shape;
	import flash.display.Sprite;
	import flash.text.TextField;

	// The movie of friends' health bars (src/game/UiHealthHud.cpp loads it as Interface/F4Multiplayer/HealthHud.swf): over
	// each friend's head their name and a bar with their health. It takes no input. The plugin sets everything through
	// SetBars, every frame, from inside the menu's own update.
	public class HealthHud extends MovieClip
	{
		// HealthBarRules::Look.
		private static const FINE:int = 0;
		private static const HURT:int = 1;
		private static const LOW:int = 2;
		private static const DOWN:int = 3;
		private static const DEAD:int = 4;

		private static const FIELDS:int = 8;  // of each bar in SetBars' list
		private static const WIDTH:Number = 92;
		private static const HEIGHT:Number = 7;
		private static const BORDER:Number = 1.5;
		private static const DARK:uint = 0x101010;
		private static const LOST:uint = 0xF2F2F2;  // what was just lost, before it drains
		private static const NAME_SIZE:Number = 16;
		private static const NOTE_SIZE:Number = 13;
		private static const EASE:Number = 0.3;    // of the way each frame, the bar to the health
		private static const DRAIN:Number = 0.06;  // and what was lost after it

		private var bars:Object = {};  // by player id

		public function HealthHud()
		{
			super();
			mouseEnabled = false;
			mouseChildren = false;
		}

		// The bars there are, FIELDS values each: player id, name, health (0 to 100; down: the time left to help them), look, x, y, scale, the note under it.
		public function SetBars(a_values:Array):void
		{
			var id:String;
			for (id in bars) {
				bars[id].seen = false;
			}
			for (var at:int = 0; at + FIELDS <= a_values.length; at += FIELDS) {
				id = "p" + int(a_values[at]);
				if (!bars[id]) {
					bars[id] = NewBar(Number(a_values[at + 2]));
				}
				Set(bars[id], a_values, at);
			}
			for (id in bars) {
				bars[id].root.visible = bars[id].seen;
			}
		}

		private function NewBar(a_health:Number):Object
		{
			var root:Sprite = new Sprite();
			var back:Shape = new Shape();
			back.graphics.beginFill(DARK, 0.75);
			back.graphics.drawRect(-WIDTH / 2 - BORDER, -HEIGHT - BORDER, WIDTH + BORDER * 2, HEIGHT + BORDER * 2);
			back.graphics.endFill();
			root.addChild(back);
			var fill:Shape = new Shape();
			root.addChild(fill);
			var made:Object = { root: root, fill: fill, now: a_health, lost: a_health, drawn: "", ticks: 0, seen: false };
			for each (var part:String in [ "nameShadow", "nameText", "noteShadow", "noteText" ]) {
				var text:TextField = Style.Text("", part.indexOf("name") == 0 ? NAME_SIZE : NOTE_SIZE, Style.WHITE, 1, Style.BOLD_FONT);
				root.addChild(text);
				made[part] = text;
			}
			addChild(root);
			return made;
		}

		private function Set(a_bar:Object, a_values:Array, a_at:int):void
		{
			var look:int = int(a_values[a_at + 3]);
			var health:Number = look == DEAD ? 0 : Number(a_values[a_at + 2]);
			var root:Sprite = a_bar.root;
			root.x = Number(a_values[a_at + 4]);
			root.y = Number(a_values[a_at + 5]);
			root.scaleX = Number(a_values[a_at + 6]);
			root.scaleY = root.scaleX;
			a_bar.seen = true;
			a_bar.ticks++;
			// Down: it beats, to be noticed.
			root.alpha = look == DOWN ? 0.7 + 0.3 * Math.sin(a_bar.ticks * 0.12) : look == DEAD ? 0.5 : 1;

			a_bar.now += (health - a_bar.now) * EASE;
			if (Math.abs(health - a_bar.now) < 0.3) {
				a_bar.now = health;
			}
			a_bar.lost = a_bar.lost <= a_bar.now ? a_bar.now : Math.max(a_bar.now, a_bar.lost - Math.max(0.3, (a_bar.lost - a_bar.now) * DRAIN));

			var drawn:String = a_bar.now.toFixed(1) + "/" + a_bar.lost.toFixed(1) + "/" + look;
			if (a_bar.drawn != drawn) {  // drawn afresh only when it looks different
				a_bar.drawn = drawn;
				var g:Graphics = a_bar.fill.graphics;
				g.clear();
				Part(g, LOST, a_bar.now, a_bar.lost);
				Part(g, ColorOf(look), 0, a_bar.now);
				if (look == DOWN) {
					g.lineStyle(1.5, ColorOf(look));
					g.drawRect(-WIDTH / 2 - BORDER, -HEIGHT - BORDER, WIDTH + BORDER * 2, HEIGHT + BORDER * 2);
				}
			}
			SetText(a_bar.nameShadow, a_bar.nameText, String(a_values[a_at + 1]), Style.WHITE, -HEIGHT - 26);
			SetText(a_bar.noteShadow, a_bar.noteText, String(a_values[a_at + 7]), ColorOf(DOWN), 2);
		}

		private function Part(a_graphics:Graphics, a_color:uint, a_from:Number, a_to:Number):void
		{
			if (a_to > a_from) {
				a_graphics.beginFill(a_color);
				a_graphics.drawRect(-WIDTH / 2 + WIDTH * a_from / 100, -HEIGHT, WIDTH * (a_to - a_from) / 100, HEIGHT);
				a_graphics.endFill();
			}
		}

		private function SetText(a_shadow:TextField, a_text:TextField, a_value:String, a_color:uint, a_y:Number):void
		{
			if (a_text.text == a_value) {
				return;
			}
			a_shadow.text = a_value;
			a_shadow.textColor = DARK;
			a_text.text = a_value;
			a_text.textColor = a_color;
			a_text.x = -a_text.width / 2;
			a_text.y = a_y;
			a_shadow.x = a_text.x + 1;
			a_shadow.y = a_y + 1;
		}

		private function ColorOf(a_look:int):uint
		{
			switch (a_look) {
			case FINE:
				return 0x4FD05A;
			case HURT:
				return 0xF2C230;
			default:
				return 0xE8402F;
			}
		}
	}
}
