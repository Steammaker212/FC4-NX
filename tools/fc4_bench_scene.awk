# Which scene a bench run measured, from fc4.log's "N game frames ...; M draws" lines (log_level info): gameplay draws
# 600+ a frame, the loading screen ~100 (2026-12-21: a loading screen was taken for the village). A cutscene draws like
# gameplay: look at g0-g2.jpg too.
/ game frames \(/ {
  match($0, /[0-9]+ game frames/); f[n % 3] = substr($0, RSTART) + 0
  match($0, /[0-9]+ draws/);       d[n % 3] = substr($0, RSTART) + 0
  n++
}
END {
  for (i = 0; i < 3; i++) { ft += f[i]; dt += d[i] }
  if (ft) printf "%d draws a frame%s\n", dt / ft, dt / ft < 300 ? ": NOT GAMEPLAY (loading or menu)" : ""
}
