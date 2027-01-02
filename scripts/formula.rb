require "language/node"

class Afenestra < Formula
  include Language::Node::Shebang

  desc "Tiled Blood terminal for shells, 3Draft scenes and graphical programs"
  homepage "https://github.com/Pengeszikra/afenestra"
  url "https://github.com/Pengeszikra/afenestra/releases/download/v@VERSION@/afenestra-@VERSION@-macos-arm64.tar.gz"
  sha256 "@SHA256 macos-arm64@"
  license "MIT"

  depends_on arch: :arm64
  depends_on macos: :sequoia
  depends_on "node"
  depends_on "sdl2-compat"

  def install
    guest = buildpath/"build/afna-guest.dylib"
    sdl = formula_opt_lib("sdl2-compat")/"libSDL2-2.0.0.dylib"
    chmod 0755, guest
    MachO::Tools.change_install_name(guest, "@rpath/libSDL2-2.0.0.dylib", sdl.to_s)
    MachO.codesign!(guest)
    bin.install "rafna"
    pkgshare.install "licenses"
    libexec.install "assets", "build", "native", "npm", "package.json"
    rewrite_shebang detected_node_shebang, libexec/"npm/afna.js"
    chmod 0755, libexec/"npm/afna.js"
    bin.install_symlink libexec/"npm/afna.js" => "afna"
  end

  def caveats
    <<~EOS
      To start Afenestra from Spotlight, the Finder or the Dock, run this now and after each upgrade:
        afna install-app

      3Draft scenes open in the Bloo3D-Ray editor when it is installed too:
        brew install pengeszikra/tap/bloo3d-ray

      `afna web` needs Blood Browser. This puts it on your PATH if ~/.local/bin is there:
        sh #{opt_libexec}/native/get-browser.sh ~/.local/bin/blood-browser
    EOS
  end

  test do
    assert_match version.to_s, shell_output("#{bin}/afna --version")
    assert_match version.to_s, shell_output("#{bin}/rafna --version")
    assert_match "record", shell_output("#{libexec}/build/afna --help")
    system "codesign", "--verify", "--strict", libexec/"build/afna-guest.dylib"
    # What install-app does, without telling the Finder about it.
    (testpath/"app.mjs").write <<~JS
      import { makeApp } from "#{libexec}/npm/app.js";
      makeApp({ native: "#{libexec}/build/afna", root: "#{libexec}", folder: "#{testpath}" });
    JS
    system formula_opt_bin("node")/"node", "app.mjs"
    assert_path_exists testpath/"Afenestra.app/Contents/MacOS/afna-guest.dylib"
    system "codesign", "--verify", "--strict", testpath/"Afenestra.app"
  end
end
