# gedit-emb-terminal
Embedded-Terminal-Plugin written in C for GEdit ( GEdit v51 later )

# 概要
これはC言語により作成された **GEdit v51** 以降向けのプラグインです。  
以前のものは **Python** により作成されており、最新バージョンの方針で動作しなくなったので **AI** を使用し新規作成して見ました。

# 動作環境
Debian 7.3.8-1 (2026-12-06) x86_64 GNU/Linux(sid)  
GEdit v51.1

# Google検索（AI）に依る作成手順 
1. Googleで以下の文章を検索します：  
主検索文：「gedit51 plugin作成 embedded terminal C言語」  
追加文１：ヘッダとパネル追加メソッドを合わせてください　　(一部エラー修正)  
追加文２：terminalの右クリックでファイルのディレクトリに移動する機能の追加

2. 作業ディレクトリを作成し生成ファイルを置きます：
~~~
src_dir
   ├── c-terminal-plugin.c
   ├── c-terminal.plugin
   └── libc-terminal.so    // ３. で生成されるファイル
~~~

3. 上記で生成されたコードをコンパイルします：
~~~
# gcc -shared -fPIC c-terminal-plugin.c -o libc-terminal.so $(pkg-config --cflags libgedit-tepl-6 --libs gedit libpeas-1.0 vte-2.91)
~~~
　　※ 環境により「WARNING」「ERROR」等の出る場合は各々修正を行って下さい。

# Gedit への構築 

1. プラグインファイルを配置します：
~~~
/.local/share/gedit/plugins/
                        ├── c-terminal.plugin
                        └── libc-terminal.so
~~~
2. Preferences（設定） ⇨ Plugins  
[レ] **C Embedded Terminal**
4. Menu（&#9776;） ⇨ View  
 **Bottom Panel**  [レ]  
5. Terminal 内の右クリックでファイルのディレクトリに移動出来ます。



























  
