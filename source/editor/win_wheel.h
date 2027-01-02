/* Windows sends both discrete rotations and fractional precision-pad
 * deltas in units of 120. Keep fractional motion in the gesture.
 * SPDX-License-Identifier: GPL-3.0-only */
typedef struct {
   double last, reverse, rows;
   int target, direction, run;
   bool precise;
} WinWheel;

/* Input and output in notches. Acceleration is local to one control.
 * Shift, step pitches, menus and partial detents never accelerate. */
static double wheelMotion(WinWheel *s, double now, int target, double delta, bool accelerate) {
   if (!isfinite(delta) || !delta) return 0;
   double dt = now - s->last;
   if (!s->direction || target != s->target || dt > kScrollPause || dt < 0) {
      *s = (WinWheel){.target=target};
      dt = kScrollPause;
   }
   s->last = now;
   if (fabs(delta - round(delta)) > 1e-5) s->precise = true;
   int dir = delta > 0 ? 1 : -1;
   if (dir != s->direction) {
      s->run = 0;
      if (s->direction && s->precise) {
         /* A small bounce as the fingers lift must not turn a switch or
          * undo a step. Release all accumulated travel on a real reversal. */
         s->reverse += delta;
         if (fabs(s->reverse) < 0.125) return 0;
         delta = s->reverse;
      }
   }
   s->reverse = 0;
   s->direction = dir;
   if (!accelerate || s->precise || dt > .165) s->run = 0;
   if (!accelerate || s->precise) return delta;
   /* One slow notch remains about one unit on a 0..127 dial. */
   if (s->run < 5) ++s->run;
   double speed = fmin(1.0,fmax(0,(.165-dt)/.12));
   return delta * (1 + (s->run-1)*speed);
}
