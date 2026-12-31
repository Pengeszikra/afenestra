//! Rust terminal frontend. Only explicit graphical requests cross into afna.
use crossterm::{
    cursor,
    event::{self, Event, KeyCode as K, KeyEvent, KeyEventKind, KeyModifiers as M},
    execute, queue,
    style::{Attribute, Color, SetAttribute, SetBackgroundColor, SetForegroundColor},
    terminal as term,
};
use portable_pty::{native_pty_system, Child, CommandBuilder, MasterPty, PtySize};
use std::{
    env,
    io::{self, IsTerminal, Read, Write},
    process::Command,
    sync::{
        atomic::{AtomicBool, Ordering},
        Arc, Mutex,
    },
    thread,
    time::Duration,
};
type Result<T> = std::result::Result<T, Box<dyn std::error::Error + Send + Sync>>;

const HELP: &str = "Afenestra — Rust terminal
rafna                     open your shell in the current terminal
rafna --run COMMAND       start with a command
Ctrl+B then % / \"         split right / below (all panes share the axis)
Ctrl+B then n / p         next / previous pane
Ctrl+B then Ctrl+B        send Ctrl+B to the shell
exit                      close the active shell

Graphics require afna on PATH or AFNA_BIN:
rafna [--view] SCENE.3draft | open SCENE | web URL | run PROGRAM [ARGS...]";

struct Pane {
    master: Box<dyn MasterPty + Send>,
    child: Box<dyn Child + Send + Sync>,
    input: Box<dyn Write + Send>,
    parser: Arc<Mutex<vt100::Parser>>,
    dirty: Arc<AtomicBool>,
}
impl Drop for Pane {
    fn drop(&mut self) {
        let _ = self.child.kill();
        let _ = self.child.wait();
    }
}
impl Pane {
    fn start(size: PtySize) -> Result<Self> {
        let pair = native_pty_system().openpty(size)?;
        let mut cmd = CommandBuilder::new_default_prog();
        cmd.env("TERM", "xterm-256color");
        cmd.cwd(env::current_dir()?);
        let mut output = pair.master.try_clone_reader()?;
        let input = pair.master.take_writer()?;
        let child = pair.slave.spawn_command(cmd)?;
        let parser = Arc::new(Mutex::new(vt100::Parser::new(size.rows, size.cols, 0)));
        let dirty = Arc::new(AtomicBool::new(true));
        let pane = Self {
            master: pair.master,
            child,
            input,
            parser: parser.clone(),
            dirty: dirty.clone(),
        };
        thread::spawn(move || {
            let mut buf = [0; 8192];
            while let Ok(n) = output.read(&mut buf) {
                if n == 0 {
                    break;
                }
                parser.lock().unwrap().process(&buf[..n]);
                dirty.store(true, Ordering::Release);
            }
        });
        Ok(pane)
    }
    fn resize(&self, size: PtySize) -> Result<()> {
        self.master.resize(size)?;
        self.parser
            .lock()
            .unwrap()
            .screen_mut()
            .set_size(size.rows, size.cols);
        Ok(())
    }
    fn send(&mut self, bytes: &[u8]) -> Result<()> {
        self.input.write_all(bytes)?;
        self.input.flush()?;
        Ok(())
    }
}

fn key(k: KeyEvent, app: bool) -> Vec<u8> {
    let ctrl = k.modifiers.contains(M::CONTROL);
    let mut s = match k.code {
        K::Char(c) if ctrl && c.is_ascii() => ((c as u8 & 31) as char).to_string(),
        K::Char(c) => c.to_string(),
        K::Enter => "\r".into(),
        K::Tab => "\t".into(),
        K::BackTab => "\x1b[Z".into(),
        K::Esc => "\x1b".into(),
        K::Backspace => "\x7f".into(),
        K::Delete => "\x1b[3~".into(),
        K::PageUp => "\x1b[5~".into(),
        K::PageDown => "\x1b[6~".into(),
        K::Up | K::Down | K::Left | K::Right | K::Home | K::End => {
            let code = match k.code {
                K::Up => 'A',
                K::Down => 'B',
                K::Right => 'C',
                K::Left => 'D',
                K::Home => 'H',
                _ => 'F',
            };
            format!("\x1b{}{code}", if app { 'O' } else { '[' })
        }
        _ => String::new(),
    };
    if k.modifiers.contains(M::ALT) {
        s.insert(0, '\x1b')
    }
    s.into_bytes()
}

fn size((w, h): (u16, u16), n: u16, right: bool) -> PtySize {
    let rows = h.saturating_sub(1);
    let split = |d: u16| d.saturating_sub(n - 1) / n;
    PtySize {
        rows: if right { rows } else { split(rows) }.max(1),
        cols: if right { split(w) } else { w }.max(1),
        pixel_width: 0,
        pixel_height: 0,
    }
}
fn color(c: vt100::Color) -> Color {
    match c {
        vt100::Color::Default => Color::Reset,
        vt100::Color::Idx(i) => Color::AnsiValue(i),
        vt100::Color::Rgb(r, g, b) => Color::Rgb { r, g, b },
    }
}
fn draw(panes: &[Pane], active: usize, right: bool, dims: (u16, u16), prefix: bool) -> Result<()> {
    let mut out = Vec::new();
    queue!(
        out,
        cursor::Hide,
        SetAttribute(Attribute::Reset),
        term::Clear(term::ClearType::All)
    )?;
    let s = size(dims, panes.len() as u16, right);
    let mut caret = None;
    for (i, p) in panes.iter().enumerate() {
        let (x, y) = if right {
            ((s.cols + 1) * i as u16, 0)
        } else {
            (0, (s.rows + 1) * i as u16)
        };
        let lock = p.parser.lock().unwrap();
        let screen = lock.screen();
        for r in 0..s.rows {
            if y + r >= dims.1.saturating_sub(1) {
                break;
            }
            let mut next = None;
            for c in 0..s.cols {
                if x + c >= dims.0 {
                    break;
                }
                let Some(cell) = screen.cell(r, c) else {
                    continue;
                };
                if cell.is_wide_continuation()
                    || (!cell.has_contents()
                        && cell.bgcolor() == vt100::Color::Default
                        && !cell.inverse())
                {
                    continue;
                }
                if next != Some(c) {
                    queue!(out, cursor::MoveTo(x + c, y + r))?
                }
                next = Some(c + if cell.is_wide() { 2 } else { 1 });
                queue!(
                    out,
                    SetAttribute(Attribute::Reset),
                    SetForegroundColor(color(cell.fgcolor())),
                    SetBackgroundColor(color(cell.bgcolor()))
                )?;
                for (on, a) in [
                    (cell.bold(), Attribute::Bold),
                    (cell.italic(), Attribute::Italic),
                    (cell.underline(), Attribute::Underlined),
                    (cell.inverse(), Attribute::Reverse),
                ] {
                    if on {
                        queue!(out, SetAttribute(a))?
                    }
                }
                out.extend_from_slice(if cell.has_contents() {
                    cell.contents().as_bytes()
                } else {
                    b" "
                });
            }
        }
        if i == active && !screen.hide_cursor() {
            let (r, c) = screen.cursor_position();
            caret = Some((x + c.min(s.cols - 1), y + r));
        }
    }
    let status = format!(
        " rafna {}/{}  {}  % right  \" down  n/p switch",
        active + 1,
        panes.len(),
        if prefix { "KEY" } else { "Ctrl+B" }
    );
    queue!(
        out,
        SetAttribute(Attribute::Reset),
        cursor::MoveTo(0, dims.1.saturating_sub(1)),
        SetAttribute(Attribute::Reverse)
    )?;
    out.extend_from_slice(
        &status.as_bytes()[..status.len().min(dims.0.saturating_sub(1) as usize)],
    );
    queue!(out, SetAttribute(Attribute::Reset))?;
    if let Some((x, y)) = caret {
        if x < dims.0 && y < dims.1 {
            queue!(out, cursor::MoveTo(x, y), cursor::Show)?
        }
    }
    let mut stdout = io::stdout().lock();
    stdout.write_all(&out)?;
    stdout.flush()?;
    Ok(())
}
struct Restore;
impl Drop for Restore {
    fn drop(&mut self) {
        let _ = execute!(
            io::stdout(),
            event::DisableBracketedPaste,
            term::LeaveAlternateScreen,
            cursor::Show
        );
        let _ = term::disable_raw_mode();
    }
}
fn workspace(initial: Option<String>) -> Result<()> {
    if !io::stdin().is_terminal() || !io::stdout().is_terminal() {
        return Err("rafna requires an interactive terminal".into());
    }
    let mut dims = term::size()?;
    let mut panes = vec![Pane::start(size(dims, 1, true))?];
    term::enable_raw_mode()?;
    let _restore = Restore;
    execute!(
        io::stdout(),
        term::EnterAlternateScreen,
        event::EnableBracketedPaste
    )?;
    if let Some(cmd) = initial {
        panes[0].send(format!("{cmd}\r").as_bytes())?
    }
    let (mut active, mut right, mut prefix, mut layout, mut redraw) = (0, true, false, true, true);
    loop {
        for i in (0..panes.len()).rev() {
            if panes[i].child.try_wait()?.is_some() {
                panes.remove(i);
                if panes.is_empty() {
                    return Ok(());
                }
                if i < active || active == panes.len() {
                    active -= 1
                }
                layout = true;
            }
        }
        if layout {
            let s = size(dims, panes.len() as u16, right);
            for p in &panes {
                p.resize(s)?
            }
            layout = false;
            redraw = true;
        }
        for p in &panes {
            redraw |= p.dirty.swap(false, Ordering::Acquire)
        }
        if redraw {
            draw(&panes, active, right, dims, prefix)?;
            redraw = false;
        }
        if !event::poll(Duration::from_millis(20))? {
            continue;
        }
        match event::read()? {
            Event::Resize(w, h) => {
                dims = (w, h);
                layout = true;
            }
            Event::Paste(text) => {
                let bracketed = panes[active]
                    .parser
                    .lock()
                    .unwrap()
                    .screen()
                    .bracketed_paste();
                if bracketed {
                    panes[active].send(format!("\x1b[200~{text}\x1b[201~").as_bytes())?
                } else {
                    panes[active].send(text.as_bytes())?
                }
            }
            Event::Key(k) if k.kind != KeyEventKind::Release => {
                let leader = k.code == K::Char('b') && k.modifiers.contains(M::CONTROL);
                if prefix {
                    prefix = false;
                    redraw = true;
                    match k.code {
                        K::Char('%' | '"') => {
                            let axis = k.code == K::Char('%');
                            let s = size(dims, panes.len() as u16 + 1, axis);
                            if s.rows >= 2 && s.cols >= 8 {
                                panes.push(Pane::start(s)?);
                                active = panes.len() - 1;
                                right = axis;
                                layout = true;
                            }
                        }
                        K::Char('n') => active = (active + 1) % panes.len(),
                        K::Char('p') => active = (active + panes.len() - 1) % panes.len(),
                        _ if leader => panes[active].send(&[2])?,
                        _ => {}
                    }
                } else if leader {
                    prefix = true;
                    redraw = true
                } else {
                    let app = panes[active]
                        .parser
                        .lock()
                        .unwrap()
                        .screen()
                        .application_cursor();
                    panes[active].send(&key(k, app))?
                }
            }
            _ => {}
        }
    }
}
fn run() -> Result<i32> {
    let args: Vec<_> = env::args_os().skip(1).collect();
    match args.first().and_then(|a| a.to_str()) {
        Some("--help" | "-h") => println!("{HELP}"),
        Some("--version" | "-V") => println!("rafna {}", env!("CARGO_PKG_VERSION")),
        None if args.is_empty() => workspace(None)?,
        Some("--run") => {
            if args.len() != 2 {
                return Err("expected --run COMMAND".into());
            }
            workspace(Some(args[1].to_string_lossy().into_owned()))?
        }
        _ => {
            let exe = env::var_os("AFNA_BIN").unwrap_or_else(|| "afna".into());
            let status = Command::new(exe).args(args).status().map_err(|e| {
                format!("graphics require afna ({e}). Install afna or set AFNA_BIN")
            })?;
            return Ok(status.code().unwrap_or(1));
        }
    }
    Ok(0)
}
fn main() {
    std::process::exit(run().unwrap_or_else(|e| {
        eprintln!("rafna: {e}");
        1
    }))
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn splits_reserve_status_and_gutter() {
        let s = size((81, 24), 2, true);
        assert_eq!((s.cols, s.rows), (40, 23));
        let s = size((81, 24), 2, false);
        assert_eq!((s.cols, s.rows), (81, 11));
    }
    #[test]
    fn sends_control_and_utf8() {
        assert_eq!(key(KeyEvent::new(K::Char('c'), M::CONTROL), false), [3]);
        assert_eq!(
            key(KeyEvent::new(K::Char('ő'), M::NONE), false),
            "ő".as_bytes()
        );
        assert_eq!(key(KeyEvent::new(K::Up, M::NONE), true), b"\x1bOA");
    }
}
