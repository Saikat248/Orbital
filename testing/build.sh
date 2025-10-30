clang++ -O draggable_atom.cpp  -I/opt/homebrew/Cellar/raylib/5.5/include \
					  -L/opt/homebrew/Cellar/raylib/5.5/lib  \
					  -I/opt/homebrew/Cellar/libxml2/2.13.7/include \
					  -I/opt/homebrew/Cellar/libxml2/2.13.7/lib \
					  -lraylib -framework OpenGL -framework Cocoa \
                      -framework IOKit -framework CoreVideo -lxml2 -o main
