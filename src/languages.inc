// The languages Inkling knows, one row each, sorted by display name. Adding one
// is adding a row:
//
//   id, name, other names for a Markdown fence,
//   files: ".ext" matches the end of a name (also ".bashrc"), "Name" the whole
//          name and "Name*" its beginning,
//   engine, flags,
//   keywords, types, constants, built-in functions,
//   line comments, block comment openers and closers (in the same order),
//   words that indent the next line ("^if" at the start of a line, "$then" at
//   its end), words that go back one level.
//
// For CSS and markup, which have scanners of their own, the word lists only
// feed the suggestions: properties and values, tags and attributes.

#define C_KEYWORDS \
    "auto break case const continue default do else enum extern for goto if inline register restrict return sizeof static " \
    "struct switch typedef union volatile while alignas alignof static_assert thread_local typeof _Alignas _Alignof _Atomic " \
    "_Generic _Noreturn _Static_assert _Thread_local"
#define C_TYPES \
    "char double float int long short signed unsigned void bool size_t ssize_t ptrdiff_t intptr_t uintptr_t int8_t int16_t " \
    "int32_t int64_t uint8_t uint16_t uint32_t uint64_t intmax_t uintmax_t wchar_t time_t off_t pid_t va_list FILE _Bool _Complex"
#define C_BUILTINS \
    "printf fprintf sprintf snprintf scanf sscanf puts putchar getchar fgets fputs fopen fclose fread fwrite fseek ftell malloc " \
    "calloc realloc free memcpy memmove memset memcmp strlen strcpy strncpy strcat strcmp strncmp strchr strstr strtol strtod atoi " \
    "exit abort assert perror qsort"
#define CPP_KEYWORDS \
    "alignas alignof and asm auto break case catch class co_await co_return co_yield concept const const_cast consteval constexpr " \
    "constinit continue decltype default delete do dynamic_cast else enum explicit export extern final for friend goto if import " \
    "inline module mutable namespace new noexcept not operator or override private protected public register reinterpret_cast " \
    "requires return sizeof static static_assert static_cast struct switch template this thread_local throw try typedef typeid " \
    "typename union using virtual volatile while xor"
#define CPP_TYPES \
    "char char8_t char16_t char32_t double float int long short signed unsigned void bool size_t ptrdiff_t wchar_t int8_t int16_t " \
    "int32_t int64_t uint8_t uint16_t uint32_t uint64_t std string string_view vector map set unordered_map unordered_set array " \
    "deque list pair tuple optional variant function unique_ptr shared_ptr weak_ptr"
#define JS_KEYWORDS \
    "as async await break case catch class const continue debugger default delete do else export extends finally for from " \
    "function get if import in instanceof let new of return set static super switch this throw try typeof var void while with yield"
#define JS_BUILTINS \
    "console window document navigator location localStorage sessionStorage fetch setTimeout setInterval clearTimeout clearInterval " \
    "requestAnimationFrame parseInt parseFloat isNaN Math JSON Object Array String Number Boolean Symbol BigInt Promise Proxy " \
    "Reflect Date Map Set WeakMap WeakSet RegExp Error TypeError RangeError Intl URL require module exports process globalThis"
#define HTML_TAGS \
    "a abbr address article aside audio b base blockquote body br button canvas caption cite code col colgroup data datalist dd " \
    "del details dfn dialog div dl dt em embed fieldset figcaption figure footer form h1 h2 h3 h4 h5 h6 head header hr html i " \
    "iframe img input ins kbd label legend li link main map mark meta meter nav noscript object ol optgroup option output p " \
    "picture pre progress q s samp script search section select slot small source span strong style sub summary sup svg table " \
    "tbody td template textarea tfoot th thead time title tr track u ul var video wbr"
#define HTML_ATTRS \
    "accept action alt aria-hidden aria-label async autocomplete autofocus autoplay charset checked class cols colspan content " \
    "contenteditable controls crossorigin datetime defer dir disabled download draggable enctype for height hidden href hreflang " \
    "id integrity lang list loading loop max maxlength media method min minlength multiple muted name novalidate onchange onclick " \
    "oninput onload onsubmit pattern placeholder poster preload readonly rel required role rows rowspan sandbox scope selected " \
    "sizes span spellcheck src srcset step style tabindex target title translate type value width"
#define CSS_PROPS \
    "align-content align-items align-self animation animation-delay animation-direction animation-duration animation-fill-mode " \
    "animation-iteration-count animation-name animation-timing-function appearance aspect-ratio backdrop-filter background " \
    "background-blend-mode background-clip background-color background-image background-origin background-position " \
    "background-repeat background-size border border-bottom border-bottom-color border-bottom-left-radius " \
    "border-bottom-right-radius border-bottom-width border-collapse border-color border-image border-left border-radius " \
    "border-right border-spacing border-style border-top border-top-left-radius border-top-right-radius border-width bottom " \
    "box-shadow box-sizing caret-color clear clip-path color column-count column-gap columns contain container container-type " \
    "content counter-increment counter-reset cursor direction display filter flex flex-basis flex-direction flex-flow flex-grow " \
    "flex-shrink flex-wrap float font font-family font-feature-settings font-size font-style font-variant font-weight gap grid " \
    "grid-area grid-auto-columns grid-auto-flow grid-auto-rows grid-column grid-row grid-template grid-template-areas " \
    "grid-template-columns grid-template-rows height hyphens inset isolation justify-content justify-items justify-self left " \
    "letter-spacing line-height list-style list-style-type margin margin-block margin-bottom margin-inline margin-left " \
    "margin-right margin-top mask mask-image max-height max-width min-height min-width mix-blend-mode object-fit object-position " \
    "opacity order outline outline-color outline-offset overflow overflow-wrap overflow-x overflow-y overscroll-behavior padding " \
    "padding-block padding-bottom padding-inline padding-left padding-right padding-top perspective place-content place-items " \
    "pointer-events position resize right rotate row-gap scale scroll-behavior scroll-margin scroll-padding scroll-snap-align " \
    "scroll-snap-type scrollbar-color scrollbar-width tab-size table-layout text-align text-decoration text-indent text-overflow " \
    "text-shadow text-transform text-wrap top touch-action transform transform-origin transform-style transition " \
    "transition-delay transition-duration transition-property transition-timing-function translate unicode-bidi user-select " \
    "vertical-align visibility white-space width will-change word-break word-spacing writing-mode z-index"
#define CSS_VALUES \
    "absolute auto baseline block bold border-box both center column contain content-box cover currentColor dashed dotted ease " \
    "ease-in ease-in-out ease-out fit-content fixed flex-end flex-start hidden inherit initial inline inline-block inline-flex " \
    "inset italic linear max-content min-content none normal nowrap pointer relative revert row scroll solid space-around " \
    "space-between space-evenly start static sticky stretch transparent underline unset uppercase visible wrap"
#define GLSL_TYPES \
    "bool int uint float double void vec2 vec3 vec4 ivec2 ivec3 ivec4 uvec2 uvec3 uvec4 bvec2 bvec3 bvec4 dvec2 dvec3 dvec4 mat2 " \
    "mat3 mat4 mat2x2 mat2x3 mat2x4 mat3x2 mat3x3 mat3x4 mat4x2 mat4x3 mat4x4 sampler1D sampler2D sampler3D samplerCube " \
    "sampler2DArray sampler2DShadow image2D"

const Def kDefs[] = {
    {"abap", "ABAP", "", ".abap", Generic, NoCase | NoEscapes | StarComment | DashIdents,
     "and append as assign at begin by call case catch check class clear commit constants continue create data define delete do "
     "else elseif end endcase endclass endcatch enddo endform endfunction endif endinterface endloop endmethod endselect endtry "
     "endwhile event exception exit exporting field-symbols form from function if implementation import importing in inherits "
     "initial inner insert interface into is join like loop message method methods modify move new not of on or order others "
     "perform private protected public raise raising read receiving ref refresh report return returning select-options select "
     "selection-screen set sort start-of-selection structure table tables then to try type types update using value when where "
     "while with work write",
     "c d f i n p string t x xstring", "abap_true abap_false space", "lines strlen concatenate condense split", "\"", "", "",
     "^if ^loop ^do ^while ^form ^method ^class ^case ^when ^try ^else ^elseif", "endif endloop enddo endwhile endform endmethod endclass endcase endtry else elseif"},
    {"actionscript", "ActionScript", "as as3", ".as", Generic, CFamily | RegexLit,
     "as break case catch class const continue default delete do dynamic each else extends final finally for function get if "
     "implements import in include instanceof interface internal is namespace native new override package private protected "
     "public return set static super switch this throw try typeof use var while with",
     "Array Boolean Date Function int Number Object String uint Vector void XML", "true false null undefined NaN Infinity", "trace", "//", "/*", "*/"},
    {"ada", "Ada", "adb ads", ".adb .ads .ada .gpr", Generic, NoCase | NoEscapes | PostQuote | CharQuotes,
     "abort abs abstract accept access aliased all and array at begin body case constant declare delay delta digits do else elsif "
     "end entry exception exit for function generic goto if in interface is limited loop mod new not null of or others out "
     "overriding package pragma private procedure protected raise range record rem renames requeue return reverse select separate "
     "some subtype synchronized tagged task terminate then type until use when while with xor",
     "boolean character duration float integer natural positive string wide_string", "true false", "put put_line get get_line new_line", "--", "", "",
     "$is $then $loop $begin $else $declare $record $select $private $exception", "end else elsif begin when exception private"},
    {"apache", "Apache config", "apacheconf htaccess", ".htaccess .htpasswd httpd.conf apache2.conf .vhost", Generic, NoCase | FirstWord | Jsx | PercentVars | HashWordStart,
     "", "", "on off all none granted denied", "", "#", "", ""},
    {"applescript", "AppleScript", "osascript", ".applescript", Generic, NoCase | NoSingleQuote,
     "about above after against and apart around as at back before beginning behind below beneath beside between but by "
     "considering contain contains continue copy div does eighth else end equal equals error every exit fifth first for fourth "
     "from front get given global if ignoring in instead into is it its last local me middle mod my ninth not of on onto or out "
     "over prop property put ref reference repeat return returning script second set seventh since sixth some tell tenth that the "
     "then third through thru timeout times to transaction try until where while whose with without",
     "alias application boolean class constant date file integer list number real record string text", "true false missing value pi result",
     "activate display dialog notification delay log do shell say beep", "-- #", "(*", "*)",
     "^tell ^on ^repeat ^try ^considering ^ignoring $then $else", "end else"},
    {"arduino", "Arduino", "", ".ino", Generic, HashPreproc | CFamily | RawCpp | PrintfFmt, CPP_KEYWORDS,
     CPP_TYPES " byte boolean word String", "nullptr NULL true false HIGH LOW INPUT OUTPUT INPUT_PULLUP LED_BUILTIN",
     "setup loop pinMode digitalWrite digitalRead analogRead analogWrite delay delayMicroseconds millis micros map constrain "
     "random randomSeed attachInterrupt tone noTone Serial Wire SPI",
     "//", "/*", "*/"},
    {"asciidoc", "AsciiDoc", "adoc", ".adoc .asciidoc", ProseText, Prose, "", "", "", "", "//", "////", "////"},
    {"asm", "Assembly", "assembly nasm masm gas x86asm s", ".asm .s .nasm .masm .a51", Generic, NoCase | Labels | FirstWord | DotDirective | PercentWords | HashWordStart,
     "section segment global extern bits org db dw dd dq dt resb resw resd resq equ times proc endp macro endm public offset ptr",
     "al ah ax eax rax bl bh bx ebx rbx cl ch cx ecx rcx dl dh dx edx rdx si esi rsi di edi rdi sp esp rsp bp ebp rbp ip eip rip r8 "
     "r9 r10 r11 r12 r13 r14 r15 r8d r9d r10d r11d r12d r13d r14d r15d xmm0 xmm1 xmm2 xmm3 xmm4 xmm5 xmm6 xmm7 cs ds es fs gs ss "
     "x0 x1 x2 x3 x4 x5 x6 x7 x8 w0 w1 w2 w3 lr pc r0 r1 r2 r3 r4 r5 r6 r7 byte word dword qword",
     "", "", "; // #", "/*", "*/"},
    {"astro", "Astro", "", ".astro", Markup, Templates, HTML_TAGS, HTML_ATTRS, "", "", "", "<!--", "-->"},
    {"autohotkey", "AutoHotkey", "ahk", ".ahk", Generic, NoCase | NoEscapes | PercentVars | HashPreproc,
     "break case catch class continue default else extends finally for global goto if in is isset local loop new not or and return "
     "static super switch this throw try until while",
     "", "true false", "MsgBox Send SendInput Run RunWait Sleep WinActivate WinWait WinExist Click MouseMove ToolTip InputBox SetTimer "
     "FileRead FileAppend RegExMatch RegExReplace StrReplace StrSplit SubStr Hotkey",
     ";", "/*", "*/"},
    {"autoit", "AutoIt", "au3", ".au3", Generic, NoCase | NoEscapes | DollarVars | HashPreproc | AtVars,
     "and byref case const continuecase continueloop default dim do else elseif endfunc endif endselect endswitch endwith enum "
     "exit exitloop for func global if in local next not or redim return select static step switch then to until volatile wend "
     "while with",
     "", "true false null", "MsgBox ConsoleWrite Run Sleep Send WinActivate WinWait FileRead FileWrite StringSplit", ";", "", "",
     "^func ^while ^for ^select ^switch ^case ^with ^do $then ^else", "endfunc wend next endselect endswitch endwith endif else elseif until"},
    {"awk", "AWK", "gawk mawk", ".awk .gawk", Generic, DollarVars | RegexLit | PrintfFmt | NoSingleQuote,
     "BEGIN END BEGINFILE ENDFILE break case continue default delete do else exit for function getline if in next nextfile return switch while",
     "", "NR NF FS OFS RS ORS FILENAME FNR ENVIRON ARGC ARGV SUBSEP RSTART RLENGTH",
     "print printf gsub sub match split substr length index sprintf tolower toupper system int rand srand sqrt", "#", "", ""},
    {"ballerina", "Ballerina", "bal", ".bal", Generic, CFamily | BacktickMulti,
     "abstract annotation any as break catch check checkpanic class client const continue distinct do else enum external fail final "
     "foreach fork from function if import in is isolated let limit listener lock map match new object on order outer panic "
     "private public readonly record remote resource return returns select service source start stream table transaction trap type "
     "typeof var wait where while worker xmlns",
     "anydata boolean byte decimal error float future handle int json never string xml", "true false null", "", "//", "", ""},
    {"bash", "Bash", "sh shell zsh ksh shellscript console terminal",
     ".sh .bash .zsh .ksh .bashrc .bash_profile .bash_aliases .bash_logout .zshrc .zshenv .zprofile .profile .xinitrc .xprofile "
     ".install .ebuild .eclass .command PKGBUILD APKBUILD .envrc",
     Generic, Common | DollarVars | BacktickLine | HashWordStart | MultiStrings | Heredoc,
     "if then else elif fi for while until do done case esac in function select time return local export readonly declare "
     "typeset unset shift break continue exit trap source alias",
     "", "true false",
     "echo printf cd pwd read test eval exec set ls cat grep sed awk find xargs sort uniq head tail cut tr tee touch mkdir rm cp mv "
     "ln chmod chown sudo kill sleep wait date basename dirname which command getopts curl wget ssh scp rsync tar gzip unzip git "
     "docker systemctl apt dnf pacman yay brew npm make",
     "#", "", "", "$then $do $else $in ^then ^do ^else", "fi done esac else elif"},
    {"batch", "Batch", "bat cmd dos", ".bat .cmd", Generic, Common | NoCase | PercentVars | NoEscapes | NoSingleQuote,
     "echo set if else goto call exit for in do not exist defined errorlevel setlocal endlocal pause cls cd start shift "
     "equ neq lss leq gtr geq choice title",
     "", "on off nul", "copy xcopy robocopy move del rmdir mkdir dir type find findstr tasklist taskkill reg sc net ping timeout", "rem ::", "", ""},
    {"bibtex", "BibTeX", "bib", ".bib .bibtex", Generic, NoCase | Annotations | KeyEquals | NoSingleQuote, "", "",
     "jan feb mar apr may jun jul aug sep oct nov dec",
     "author title journal year volume number pages publisher booktitle editor doi url isbn issn month note", "%", "", ""},
    {"bicep", "Bicep", "", ".bicep .bicepparam", Generic, DollarBrace | TripleSingle | Annotations,
     "existing for from func if import in module output param provider resource targetScope type using var", "array bool int object string",
     "true false null", "concat resourceGroup subscription uniqueString toLower toUpper", "//", "/*", "*/"},
    {"blade", "Blade", "", ".blade.php", Markup, Templates | AtDirectives, HTML_TAGS, HTML_ATTRS, "", "", "", "{{--", "--}}"},
    {"c", "C", "h", ".c .h .y .l .yy .ll", Generic, Common | HashPreproc | StringPrefix | PrintfFmt, C_KEYWORDS, C_TYPES, "NULL true false nullptr stdin stdout stderr EOF",
     C_BUILTINS, "//", "/*", "*/"},
    {"csharp", "C#", "cs c# dotnet", ".cs .csx .cake", Generic, Common | HashPreproc | CFamily | Triple,
     "abstract as async await base break case catch checked class const continue default delegate do else enum event "
     "explicit extern file finally fixed for foreach get global goto if implicit in init interface internal is lock nameof "
     "namespace new operator out override params partial private protected public readonly record ref required return "
     "sealed set sizeof stackalloc static struct switch this throw try typeof unchecked unsafe using value var virtual "
     "volatile when where while with yield",
     "bool byte sbyte char decimal double float int uint nint nuint long ulong short ushort object string void dynamic List Dictionary "
     "IEnumerable Task DateTime Exception",
     "true false null", "Console WriteLine ReadLine Parse TryParse ToString Select Where FirstOrDefault ToList", "//", "/*", "*/"},
    {"cpp", "C++", "c++ cc cxx hpp hh hxx h++ ino", ".cpp .cc .cxx .c++ .hpp .hh .hxx .h++ .ipp .tpp .inl .ixx .cppm .txx", Generic,
     Common | HashPreproc | CFamily | RawCpp | PrintfFmt, CPP_KEYWORDS, CPP_TYPES, "nullptr NULL true false",
     "cout cin cerr endl printf move forward make_unique make_shared begin end size push_back emplace_back sort find to_string getline",
     "//", "/*", "*/"},
    {"chapel", "Chapel", "chpl", ".chpl", Generic, CFamily | Nested,
     "as atomic begin break by class cobegin coforall config const continue defer delete do domain else enum except export extern "
     "for forall forwarding if import in index inline inout iter label let lifetime local locale module new nil noinit on only "
     "operator otherwise out override param private proc prototype public record reduce ref require return scan select serial "
     "shared single sparse subdomain sync then throw throws try type union unmanaged use var when where while with yield zip",
     "bool bytes complex imag int real string uint void", "true false nil", "writeln write readln", "//", "/*", "*/"},
    {"clojure", "Clojure", "clj cljs cljc edn", ".clj .cljs .cljc .edn .bb", Generic, LispLike | NoSingleQuote | MultiStrings,
     "def defn defn- defmacro defmethod defmulti defonce defprotocol defrecord deftype do doseq dotimes fn for if if-let if-not "
     "let letfn loop ns quote recur reify require throw try catch finally var when when-let when-not cond condp case import use "
     "binding with-open and or not -> ->> as->",
     "", "true false nil", "map filter reduce assoc dissoc conj get first rest next cons count str println prn atom swap! reset! deref apply partial comp", ";", "", ""},
    {"cmake", "CMake", "", ".cmake CMakeLists.txt", Generic, NoCase | DollarVars | MultiStrings | NoSingleQuote,
     "if elseif else endif foreach endforeach while endwhile function endfunction macro endmacro return break continue include "
     "find_package project add_executable add_library add_subdirectory add_custom_command add_custom_target add_definitions "
     "add_compile_options add_test enable_testing target_link_libraries target_include_directories target_compile_definitions "
     "target_compile_options target_compile_features target_sources set set_property set_target_properties unset option message "
     "install configure_file file string list get_filename_component execute_process find_library find_path find_program "
     "cmake_minimum_required cmake_policy cmake_parse_arguments",
     "public private interface required components static shared module object imported alias cache force string bool path "
     "filepath internal version languages destination targets files directory",
     "on off true false and or not defined exists strequal matches equal less greater status fatal_error warning", "", "#", "#[[", "]]",
     "^if ^elseif ^else ^foreach ^while ^function ^macro", "endif elseif else endforeach endwhile endfunction endmacro"},
    {"cobol", "COBOL", "cbl", ".cob .cbl .cpy .cobol", Generic, NoCase | NoEscapes | DashIdents | StarComment,
     "accept add assign call close compute configuration copy data delete display divide division else end end-evaluate end-if "
     "end-perform end-read environment evaluate exit fd file file-control go goback identification if initialize input-output "
     "inspect into is linkage move multiply not occurs of open or organization perform pic picture procedure program program-id "
     "read redefines rewrite run search section select set sort stop string subtract then through thru times to unstring until "
     "using value values varying when with working-storage write",
     "comp comp-3 binary packed-decimal", "zero zeros zeroes space spaces high-values low-values true false", "", "*>", "", "",
     "^if ^else ^evaluate ^perform", "end-if else end-evaluate end-perform"},
    {"coffeescript", "CoffeeScript", "coffee cson", ".coffee .cson .litcoffee Cakefile", Generic,
     TwoSpaces | PascalTypes | RegexLit | HashInterp | Triple | TripleSingle | MultiStrings | AtVars,
     "and await break by case catch class continue debugger delete do else export extends finally for from if import in instanceof "
     "is isnt loop new not of or own return super switch then this throw try typeof unless until when while yield",
     "", "true false null undefined yes no on off", JS_BUILTINS, "#", "###", "###", "^class ^if ^else ^for ^while ^unless ^switch ^when ^try ^catch $-> $=>", "else"},
    {"common-lisp", "Common Lisp", "lisp cl commonlisp", ".lisp .lsp .asd", Generic, LispLike | NoSingleQuote | MultiStrings | Nested,
     "and block case catch cond declaim declare defclass defconstant defgeneric define-condition define-compiler-macro defmacro "
     "defmethod defpackage defparameter defstruct defsystem deftype defun defvar destructuring-bind do do* dolist dotimes "
     "ecase eval-when flet function go handler-case if in-package labels lambda let let* loop macrolet multiple-value-bind or "
     "prog prog1 progn quote return return-from setf setq tagbody the throw typecase unless unwind-protect when with-open-file "
     "with-slots",
     "", "t nil", "car cdr cons list append mapcar reduce format print princ length nth first rest push pop gethash funcall apply eq eql equal not null", ";", "#|", "|#"},
    {"coq", "Coq / Rocq", "rocq", "", Generic, PrimeIdents | Nested | NoEscapes,
     "as at cofix Definition Example else end exists exists2 fix Fixpoint for forall fun if in Import Export Inductive CoInductive "
     "Lemma Theorem Corollary Proposition Remark Fact let match Module Notation Open Scope Parameter Axiom Hypothesis Proof Qed "
     "Defined Admitted Record Require Section End Variable Structure return Set Prop Type then using where with Ltac Goal Check",
     "nat bool list option string Z N Q R", "true false None Some nil O S", "intros apply rewrite simpl reflexivity induction destruct "
     "unfold auto eauto lia omega exact assumption inversion split left right trivial constructor", "", "(*", "*)"},
    {"crystal", "Crystal", "cr", ".cr", Generic, TwoSpaces | PascalTypes | RubyLike | Annotations,
     "abstract alias annotation as asm begin break case class def do else elsif end ensure enum extend for fun if in include "
     "instance_sizeof is_a? lib macro module next of out pointerof private protected record require rescue responds_to? return select self "
     "sizeof struct super then type typeof uninitialized union unless until verbatim when while with yield",
     "", "true false nil", "puts print p pp raise loop getter setter property", "#", "", "",
     "^if ^unless ^while ^until ^def ^class ^module ^struct ^enum ^lib ^macro ^case ^begin ^else ^elsif ^when ^rescue ^ensure $do", "end else elsif when rescue ensure"},
    {"css", "CSS", "", ".css .pcss .postcss .wxss", Css, Common, CSS_PROPS, CSS_VALUES, "",
     "media supports keyframes import font-face layer container property charset namespace page", "", "/*", "*/"},
    {"csv", "CSV", "tsv", ".csv .tsv .psv", Csv, 0, "", "", "", "", "", "", ""},
    {"cuda", "CUDA", "", ".cu .cuh", Generic, HashPreproc | CFamily | RawCpp | PrintfFmt,
     CPP_KEYWORDS " __global__ __device__ __host__ __shared__ __constant__ __kernel__", CPP_TYPES " float2 float3 float4 int2 int3 int4 dim3",
     "nullptr NULL true false threadIdx blockIdx blockDim gridDim", "printf cudaMalloc cudaMemcpy cudaFree", "//", "/*", "*/"},
    {"cue", "CUE", "", ".cue", Generic, Triple | ParenInterp, "package import for in if let", "bool bytes float int number string uint", "true false null", "len close and or", "//", "", ""},
    {"cypher", "Cypher", "neo4j", ".cypher .cyp", Generic, NoCase | BacktickLine | DollarVars,
     "all and any as asc by call case contains create delete desc detach distinct else end ends exists foreach from in is limit "
     "load match merge none not on optional or order remove return set single skip start starts then union unwind using when where with xor yield",
     "", "true false null", "count collect id labels type size nodes relationships", "//", "/*", "*/"},
    {"cython", "Cython", "pyx", ".pyx .pxd .pxi", Generic, Triple | TripleSingle | StringPrefix | PascalTypes | Annotations | ColonIndent,
     "and as assert async await break by cdef cimport class continue cpdef ctypedef def del elif else enum except extern finally for from "
     "gil global if import in include inline is lambda nogil nonlocal not or pass raise return self struct try union while with yield",
     "int float str bool list dict set tuple bytes object complex char double long short unsigned void size_t", "True False None NULL",
     "print len range isinstance enumerate zip", "#", "", "", "", "else elif except finally"},
    {"d", "D", "dlang", ".d .di", Generic, CFamily | BacktickMulti | Annotations | Nested,
     "abstract alias align asm assert auto body break case cast catch class const continue debug default delegate delete deprecated "
     "do else enum export extern final finally for foreach foreach_reverse function goto if immutable import in inout interface "
     "invariant is lazy mixin module new nothrow out override package pragma private protected public pure ref return scope "
     "shared static struct super switch synchronized template this throw try typeid typeof union unittest version while with",
     "bool byte cdouble cfloat char dchar double float int long real short size_t string ubyte uint ulong ushort void wchar wstring",
     "true false null", "writeln writefln write format to map filter array", "//", "/* /+", "*/ +/"},
    {"dart", "Dart", "flutter", ".dart", Generic, Common | TwoSpaces | CFamily | Annotations | Triple | TripleSingle | DollarVars | DollarInterp,
     "abstract as assert async await base break case catch class const continue covariant default deferred do else enum "
     "export extends extension external factory final finally for get hide if implements import in interface is late "
     "library mixin new on operator part required rethrow return sealed set show static super switch sync this throw try "
     "typedef var when while with yield",
     "int double num String bool List Map Set Future Stream Object dynamic void Widget BuildContext State StatelessWidget StatefulWidget",
     "true false null", "print setState build runApp", "//", "/*", "*/"},
    {"dhall", "Dhall", "", ".dhall", Generic, PascalTypes | DollarBrace | NixStrings | Nested,
     "as assert else forall if in let merge missing then toMap using with", "Bool Double Integer List Natural Optional Text Type Kind",
     "True False None Some", "", "--", "{-", "-}"},
    {"diff", "Diff", "patch", ".diff .patch .rej", Diff, Common, "", "", "", "", "", "", ""},
    {"dockerfile", "Dockerfile", "docker containerfile", "Dockerfile* Containerfile* .dockerfile .containerfile Earthfile", Generic, Common | NoCase | DollarVars | DollarInterp | HashWordStart,
     "from run cmd label expose env add copy entrypoint volume user workdir arg onbuild stopsignal healthcheck shell as "
     "maintainer",
     "", "", "", "#", "", ""},
    {"elisp", "Emacs Lisp", "emacs-lisp emacs", ".el .emacs .spacemacs", Generic, LispLike | NoSingleQuote | MultiStrings,
     "and catch cond condition-case defadvice defconst defcustom defface defgroup define-derived-mode define-key defmacro defsubst defun "
     "defvar defvar-local dolist dotimes if if-let interactive lambda let let* or prog1 progn provide quote require "
     "save-excursion save-restriction setq setq-default setq-local throw unless unwind-protect use-package when when-let while with-current-buffer with-eval-after-load",
     "", "t nil", "add-hook add-to-list car cdr concat cons format funcall global-set-key goto-char insert list mapcar message not null point string-match", ";", "", ""},
    {"elixir", "Elixir", "ex exs", ".ex .exs mix.lock", Generic, TwoSpaces | PascalTypes | AtVars | ColonSyms | HashInterp | Triple | MultiStrings,
     "after alias and case catch cond def defdelegate defexception defguard defimpl defmacro defmacrop defmodule defoverridable "
     "defp defprotocol defstruct do else end fn for if import in not or quote raise receive require rescue super throw try "
     "unless unquote use when with",
     "", "true false nil", "IO Enum Map List String Keyword GenServer Agent Task inspect spawn send self length is_nil is_list", "#", "", "",
     "$do $else $-> $fn ^else ^rescue ^after ^catch", "end else rescue after catch"},
    {"elm", "Elm", "", ".elm", Generic, PascalTypes | Triple | Nested | PrimeIdents,
     "alias as case else exposing if import in infix let module of port then type where", "Bool Char Float Int List Maybe Result String Cmd Sub Html",
     "True False Nothing Just Ok Err", "map filter foldl toString text div", "--", "{-", "-}", "$of $let $in $= $then $else $->", "in else"},
    {"erb", "ERB", "eruby rhtml", ".erb .rhtml .ejs .eex .leex .heex", Markup, Templates, HTML_TAGS, HTML_ATTRS, "", "", "", "<!--", "-->"},
    {"erlang", "Erlang", "erl", ".erl .hrl .escript rebar.config .app.src", Generic, Triple,
     "after and andalso band begin bnot bor bsl bsr bxor case catch cond div else end fun if let maybe not of or orelse receive rem try when xor",
     "", "true false undefined ok error", "io lists maps spawn self register length element is_list is_atom", "%", "", "", "$-> $of $begin $receive $try", "end"},
    {"fsharp", "F#", "fs f#", ".fs .fsi .fsx .fsscript", Generic, PascalTypes | Triple | StringPrefix | HashPreproc | PrimeIdents | Nested,
     "abstract and as assert base begin class default delegate do done downcast downto elif else end exception extern finally fixed "
     "for fun function global if in inherit inline interface internal lazy let let! match match! member module mutable namespace "
     "new not of open or override private public rec return return! select static struct then to try type upcast use val void when while with yield",
     "bool byte char decimal double float int int64 list obj option seq string unit Map Set Async", "true false null None Some Ok Error",
     "printfn printf sprintf failwith ignore fst snd not id", "//", "(*", "*)", "$= $-> $then $else $with $do $try $begin", ""},
    {"fennel", "Fennel", "", ".fnl", Generic, LispLike | NoSingleQuote | MultiStrings,
     "accumulate and case collect comment do doto each eval-compiler faccumulate fcollect fn for global hashfn icollect if import-macros "
     "include lambda length let local lua macro macros match not or partial quote require-macros set tset values var when while with-open",
     "", "true false nil", "print require pairs ipairs tostring", ";", "", ""},
    {"fish", "Fish", "", ".fish", Generic, DollarVars | DollarInterp | HashWordStart | MultiStrings,
     "and argparse begin break builtin case command continue else end exec for function if in not or return set switch while source status test string",
     "", "true false", "echo printf cd read math count contains eval exit alias abbr bind fish_add_path ls cat grep sed git sudo", "#", "", "",
     "^if ^else ^for ^while ^function ^switch ^case ^begin", "end else case"},
    {"forth", "Forth", "", ".fth .4th .forth", Generic, NoCase | NoEscapes | NoSingleQuote,
     "begin case create constant do does> else endcase endof exit if immediate leave literal loop of postpone recurse repeat then until value variable while",
     "", "true false", "dup drop swap over rot emit cr type allot here", "\\", "(", ")"},
    {"fortran", "Fortran", "f90 f95 f77", ".f .f77 .f90 .f95 .f03 .f08 .for .ftn .fpp", Generic, NoCase | NoEscapes | HashPreproc,
     "allocatable allocate associate block call case class close common contains continue cycle data deallocate default dimension do "
     "elemental else elseif elsewhere end enddo endif entry equivalence exit external final forall format function go goto if "
     "implicit import in include inout inquire intent interface intrinsic kind module namelist none nullify only open operator "
     "optional out parameter pointer print private procedure program protected public pure read recursive result return save "
     "select stop submodule subroutine target then to type use value where while write",
     "character complex double integer logical precision real", ".true. .false. true false",
     "abs allocated cos exp int log matmul max min mod real reshape sin size sqrt sum trim", "!", "", "",
     "^do ^program ^module ^subroutine ^function ^select ^case ^type ^interface ^else $then", "end enddo endif else elseif contains case"},
    {"gcode", "G-code", "gcode cnc", ".gcode .gco .nc .ngc", Generic, NoSingleQuote, "", "", "", "", "; %", "(", ")"},
    {"gdscript", "GDScript", "gd godot", ".gd", Generic, TabIndent | PascalTypes | Annotations | Triple | TripleSingle | DollarVars | ColonIndent,
     "and as assert await break breakpoint class class_name const continue elif else enum extends for func if in is match not or "
     "pass preload return self signal static super var when while yield",
     "Array Basis bool Color Dictionary float int Node Node2D Node3D NodePath Object PackedScene Rect2 Resource Signal String StringName "
     "Transform2D Transform3D Variant Vector2 Vector2i Vector3 Vector3i void",
     "true false null PI TAU INF NAN",
     "print printerr push_error range load len str int abs clamp lerp min max randf randi randomize move_toward get_node queue_free _ready _process _physics_process _input",
     "#", "", "", "", "else elif"},
    {"gherkin", "Gherkin", "cucumber feature", ".feature", Generic, TwoSpaces | Annotations | Triple | HashWordStart | NoSingleQuote,
     "Feature Background Scenario Outline Example Examples Rule Given When Then And But Característica Escenario Dado Cuando Entonces Y Pero", "", "", "", "#", "", ""},
    {"gitconfig", "Git config", "", ".gitconfig .gitmodules .gitattributes .mailmap", Ini, 0, "", "", "", "", "#", "", ""},
    {"gleam", "Gleam", "", ".gleam", Generic, TwoSpaces | PascalTypes | Annotations | MultiStrings,
     "as assert auto case const delegate derive echo else fn if implement import let macro opaque panic pub test todo type use", "Int Float String Bool List Result Nil BitArray",
     "True False Nil Ok Error", "", "//", "", ""},
    {"glsl", "GLSL", "opengl shader", ".glsl .vert .frag .geom .comp .tesc .tese .vs .vsh .fsh .gshader .gdshader .rgen .rchit .rmiss", Generic, HashPreproc,
     "attribute break buffer case centroid coherent const continue default discard do else flat for highp if in inout invariant "
     "layout lowp mediump noperspective out patch precision readonly return sample shader_type render_mode shared smooth struct subroutine switch uniform varying void volatile while writeonly",
     GLSL_TYPES,
     "true false gl_Position gl_FragCoord gl_FragColor gl_VertexID gl_InstanceID gl_PointSize",
     "abs acos asin atan ceil clamp cos cross degrees distance dot exp exp2 faceforward floor fract inverse inversesqrt length log "
     "log2 max min mix mod normalize pow radians reflect refract round sign sin smoothstep sqrt step tan texture texture2D transpose dFdx dFdy fwidth main",
     "//", "/*", "*/"},
    {"go", "Go", "golang", ".go", Generic, Common | TabIndent | BacktickMulti | PrintfFmt,
     "break case chan const continue default defer else fallthrough for func go goto if import interface map package range "
     "return select struct switch type var",
     "bool byte complex64 complex128 error float32 float64 int int8 int16 int32 int64 rune string uint uint8 uint16 uint32 "
     "uint64 uintptr any comparable",
     "true false nil iota", "append cap clear close copy delete len make max min new panic print println recover fmt Println Printf Sprintf Errorf "
     "errors strings strconv context http json os time sync",
     "//", "/*", "*/"},
    {"gomod", "Go module", "go.mod", "go.mod go.work go.sum", Generic, TabIndent, "module go require replace exclude retract toolchain use", "", "", "", "//", "", ""},
    {"graphql", "GraphQL", "gql", ".graphql .gql .graphqls", Generic, TwoSpaces | DollarVars | Annotations | Triple | PascalTypes,
     "directive enum extend fragment implements input interface mutation on query repeatable scalar schema subscription type union",
     "Boolean Float ID Int String", "true false null", "", "#", "", ""},
    {"dot", "Graphviz (DOT)", "graphviz gv", ".dot .gv", Generic, TwoSpaces | HashPreproc | KeyEquals | NoSingleQuote, "digraph edge graph node strict subgraph", "", "",
     "label shape color style rankdir fillcolor fontname fontsize arrowhead", "//", "/*", "*/"},
    {"groovy", "Groovy", "gradle jenkinsfile", ".groovy .gvy .gradle .gy Jenkinsfile*", Generic, CFamily | Annotations | Triple | TripleSingle | DollarInterp,
     "abstract as assert break case catch class const continue def default do else enum extends final finally for goto if implements "
     "import in instanceof interface native new package private protected public return static strictfp super switch synchronized "
     "this throw throws trait transient try var volatile while",
     "boolean byte char double float int long short void String", "true false null",
     "println print each collect plugins dependencies implementation testImplementation repositories mavenCentral apply task pipeline agent stages stage steps sh", "//", "/*", "*/"},
    {"haml", "Haml", "", ".haml", Generic, TwoSpaces | HashInterp | PercentWords | ColonSyms, "", "", "true false nil", "", "-# /", "", ""},
    {"handlebars", "Handlebars", "hbs mustache", ".hbs .handlebars .mustache", Markup, Templates, HTML_TAGS, HTML_ATTRS, "", "", "", "{{!--", "--}}"},
    {"haskell", "Haskell", "hs", ".hs .lhs .hsc", Generic, TwoSpaces | PascalTypes | PrimeIdents | Nested,
     "as case class data default deriving do else family forall foreign hiding if import in infix infixl infixr instance let mdo "
     "module newtype of pattern proc qualified rec then type where",
     "Bool Char Double Either Float Int Integer IO Maybe Ordering Rational String Word", "True False Nothing Just Left Right LT EQ GT otherwise",
     "concat concatMap filter foldl foldr fmap fst getLine head init last length lines map mapM_ maximum mempty minimum not null print pure putStr putStrLn read return "
     "reverse show snd tail take drop words zip",
     "--", "{-", "-}", "$where $do $of $= $then $else $let $->", ""},
    {"haxe", "Haxe", "hx", ".hx .hxml", Generic, CFamily | Annotations | HashPreproc | DollarInterp | RegexLit,
     "abstract break case cast catch class continue default do dynamic else enum extends extern final for function if implements "
     "import in inline interface macro new operator overload override package private public return static switch throw try "
     "typedef untyped using var while",
     "Array Bool Dynamic Float Int Map String Void", "true false null this super", "trace", "//", "/*", "*/"},
    {"hcl", "HCL / Terraform", "terraform tf", ".tf .tfvars .hcl .nomad .tofu", Generic, TwoSpaces | DollarBrace | Heredoc | KeyEquals | NoSingleQuote,
     "data dynamic else endfor endif for for_each if in locals module moved output provider provisioner required_providers resource terraform variable",
     "any bool list map number object set string tuple", "true false null",
     "count depends_on lifecycle source version concat file format join jsonencode length lookup merge toset tostring var local each self path", "# //", "/*", "*/"},
    {"hlsl", "HLSL", "directx", ".hlsl .hlsli .fx .fxh .cginc .compute .usf .ush", Generic, HashPreproc,
     "break case cbuffer const continue default discard do else export extern for groupshared if in inline inout linear namespace "
     "nointerpolation out packoffset pass precise register return row_major sample shared static struct switch tbuffer technique typedef uniform volatile while",
     "bool int uint float half double fixed void float2 float3 float4 float2x2 float3x3 float4x4 half2 half3 half4 fixed2 fixed3 fixed4 int2 int3 int4 uint2 "
     "uint3 uint4 Buffer RWBuffer StructuredBuffer RWStructuredBuffer Texture2D Texture3D TextureCube RWTexture2D SamplerState sampler sampler2D matrix vector",
     "true false SV_Position SV_Target SV_VertexID SV_DispatchThreadID",
     "abs clamp cos cross ddx ddy distance dot exp floor fmod frac length lerp log max min mul normalize pow reflect refract round saturate sin smoothstep sqrt step tan tex2D transpose",
     "//", "/*", "*/"},
    {"html", "HTML", "htm xhtml", ".html .htm .xhtml .shtml .jsp .jspx .cfm .cfc .asp .aspx .ascx .tpl .tmpl .gohtml .wxml", Markup, Common | Templates, HTML_TAGS, HTML_ATTRS, "", "", "", "<!--", "-->"},
    {"http", "HTTP", "rest", ".http .rest", Generic, NoCase | FirstWord | KeyColon | NoSingleQuote,
     "get post put patch delete head options connect trace", "", "", "", "# //", "", ""},
    {"ignore", "Ignore list", "gitignore dockerignore",
     ".gitignore .dockerignore .npmignore .eslintignore .prettierignore .stylelintignore .hgignore .vscodeignore .ignore .gcloudignore .helmignore CODEOWNERS",
     Generic, NoSingleQuote | HashWordStart, "", "", "", "", "#", "", ""},
    {"ini", "INI", "cfg conf properties editorconfig desktop env dotenv systemd",
     ".ini .cfg .conf .properties .prefs .editorconfig .desktop .env .env.local .env.example .service .socket .timer .mount .target .path .slice .network .netdev "
     ".inf .reg .url .theme .cnf .npmrc .yarnrc .pylintrc .flake8 .coveragerc .condarc .wgetrc .tscn .tres .godot .import .container .volume "
     "config.ini .hgrc .directory .lang .ovpn",
     Ini, Common, "", "", "true false yes no on off", "", "#", "", ""},
    {"innosetup", "Inno Setup", "iss", ".iss .isl", Generic, NoCase | NoEscapes | KeyEquals | HashPreproc | BracketSections,
     "begin case const do else end except finally for function if not of or and procedure repeat then to try type until var while", "Boolean Integer String", "true false yes no nil", "", "; //", "{", "}"},
    {"janet", "Janet", "", ".janet", Generic, LispLike | NoSingleQuote | MultiStrings,
     "break case cond def defer defglobal defmacro defn do each eachk eachp error fn for forever if if-let import let loop match quote set try unless upscope use var varfn when while with",
     "", "true false nil", "print pp map filter reduce length get put array table struct tuple", "#", "", ""},
    {"java", "Java", "jsp processing", ".java .jav .pde .bsh", Generic, Common | CFamily | Annotations | Triple | PrintfFmt,
     "abstract assert break case catch class const continue default do else enum extends final finally for goto if "
     "implements import instanceof interface native new non-sealed package permits private protected public record return "
     "sealed static strictfp super switch synchronized this throw throws transient try var volatile when while yield",
     "boolean byte char double float int long short void String Integer Long Double Boolean Object List ArrayList Map HashMap Set HashSet Optional Exception RuntimeException",
     "true false null", "System out println printf print Math main length size equals hashCode toString", "//", "/*", "*/"},
    {"javascript", "JavaScript", "js jsx mjs cjs node", ".js .jsx .mjs .cjs .es6 .jsm .gs", Generic, Common | PascalTypes | BacktickMulti | RegexLit | Jsx, JS_KEYWORDS, "",
     "true false null undefined NaN Infinity", JS_BUILTINS, "//", "/*", "*/"},
    {"jinja", "Jinja / Twig", "jinja2 j2 twig liquid nunjucks django", ".jinja .jinja2 .j2 .twig .liquid .njk", Markup, Templates, HTML_TAGS, HTML_ATTRS, "", "", "", "{#", "#}"},
    {"json", "JSON", "jsonc json5 geojson webmanifest ipynb",
     ".json .jsonc .json5 .jsonl .ndjson .geojson .topojson .webmanifest .ipynb .har .avsc .gltf .asmdef .code-workspace .sublime-project .sublime-settings .tfstate "
     ".babelrc .eslintrc .prettierrc .jshintrc .swcrc .stylelintrc .bowerrc composer.lock Pipfile.lock .arb .excalidraw .lottie .uproject .uplugin .mcmeta",
     Json, Common, "", "", "true false null", "", "", "", ""},
    {"jsonnet", "Jsonnet", "libsonnet", ".jsonnet .libsonnet", Generic, TwoSpaces | MultiStrings, "assert else error for function if import importstr in local self super tensor then", "", "true false null", "std", "// #", "/*", "*/"},
    {"julia", "Julia", "jl", ".jl", Generic, PascalTypes | Annotations | Triple | DollarInterp | PostQuote | CharQuotes | Nested | MultiStrings | ColonSyms,
     "abstract baremodule begin break catch const continue do else elseif end export finally for function global if import in isa let local macro "
     "module mutable outer primitive quote return struct try type using where while",
     "Any Array Bool Char Complex Dict Float32 Float64 Int Int8 Int16 Int32 Int64 Matrix Nothing Number Real Set String Symbol Tuple UInt UInt8 Vector",
     "true false nothing missing NaN Inf pi im", "println print length size push! map filter sum zeros ones rand range typeof collect", "#", "#=", "=#",
     "^if ^elseif ^else ^for ^while ^function ^struct ^mutable ^module ^macro ^begin ^let ^try ^catch ^finally ^quote $do $begin", "end else elseif catch finally"},
    {"just", "Just", "justfile", "justfile .justfile .just", Generic, FirstWord | BacktickLine | Labels, "alias else export if import mod set", "", "true false", "", "#", "", ""},
    {"kotlin", "Kotlin", "kt kts", ".kt .kts .ktm", Generic, Common | CFamily | Annotations | Triple | DollarInterp | Nested,
     "abstract actual annotation as break by catch class companion const constructor continue crossinline data do else "
     "enum expect external final finally for fun get if import in infix init inline inner interface internal is lateinit "
     "noinline object open operator out override package private protected public reified return sealed set super "
     "suspend tailrec this throw try typealias val value var vararg when where while",
     "Int Long Short Byte Double Float Boolean Char String Unit Any Nothing List MutableList Map MutableMap Set Array Sequence Flow", "true false null",
     "println print listOf mapOf setOf mutableListOf mutableMapOf arrayOf let run also apply with require check error lazy launch async remember",
     "//", "/*", "*/"},
    {"latex", "LaTeX", "tex math katex", ".tex .sty .ltx .dtx .ins .tikz .cls", Latex, Common | Prose,
     "\\begin \\end \\section \\subsection \\subsubsection \\paragraph \\chapter \\part \\textbf \\textit \\emph \\underline \\texttt \\item \\label \\ref \\cite "
     "\\caption \\includegraphics \\usepackage \\documentclass \\newcommand \\renewcommand \\input \\include \\footnote \\title \\author \\date \\maketitle "
     "\\tableofcontents \\centering \\frac \\sqrt \\sum \\int \\prod \\lim \\left \\right \\alpha \\beta \\gamma \\delta \\epsilon \\lambda \\mu \\pi \\sigma \\theta \\omega \\infty",
     "", "", "", "%", "", ""},
    {"lean", "Lean", "lean4", ".lean", Generic, TwoSpaces | PascalTypes | Annotations | PrimeIdents | Nested,
     "abbrev axiom by calc class def deriving do else end example extends for forall from fun have if import in inductive infix "
     "instance let macro match mut mutual namespace noncomputable notation obtain open partial private protected return section "
     "show structure suffices syntax termination_by then theorem lemma universe unsafe variable where with",
     "Bool Float Int List Nat Option Prop String Type Unit", "true false none some", "exact intro intros apply rw simp rfl constructor cases induction linarith omega ring norm_num", "--", "/-", "-/"},
    {"less", "Less", "", ".less", Css, TwoSpaces | SlashComments, CSS_PROPS, CSS_VALUES, "", "media import plugin supports keyframes", "//", "/*", "*/"},
    {"llvm", "LLVM IR", "ll", ".llvm .ir", Generic, PercentWords | Annotations | Labels,
     "add alloca and ashr bitcast br call constant declare define eq exact fadd fcmp fdiv fmul fsub getelementptr global icmp inbounds inttoptr invoke label landingpad load lshr mul "
     "ne nsw nuw or phi private ptrtoint ret sdiv select sext sge sgt shl sle slt store sub switch to trunc type udiv uge ugt ule ult unreachable xor zext",
     "double float half i1 i8 i16 i32 i64 i128 ptr void", "true false null undef poison", "", ";", "", ""},
    {"lua", "Lua", "luau", ".lua .luau .rockspec .nse .wlua", Generic, Common | LongBrackets,
     "and break do else elseif end for function goto if in local not or repeat return then until while", "",
     "true false nil self", "print pairs ipairs require table string math os io coroutine type tostring tonumber setmetatable getmetatable pcall xpcall error assert select unpack next rawget rawset insert remove concat format",
     "--", "--[[", "]]", "$then $do $else $repeat ~function", "end else elseif until"},
    {"makefile", "Makefile", "make mk mak gnumake", "Makefile* GNUmakefile .mk .mak .make Kbuild", Make, TabIndent,
     "define else endef endif export ifdef ifeq ifndef ifneq include override private sinclude undefine unexport vpath", "", "",
     "abspath addprefix addsuffix basename call dir error eval filter filter-out foreach info notdir patsubst realpath shell sort strip subst warning wildcard word words",
     "#", "", ""},
    {"markdown", "Markdown source", "md mdx rmd qmd", ".mdx .rmd .qmd .mdc", ProseText, Prose, "", "", "", "", "", "<!--", "-->"},
    {"matlab", "MATLAB / Octave", "octave", ".m .octave", Generic, PostQuote | NoEscapes | PrintfFmt,
     "break case catch classdef continue else elseif end endfor endfunction endif endwhile enumeration events for function global if "
     "methods otherwise parfor persistent properties return switch try unwind_protect until while do",
     "char cell double int8 int16 int32 int64 logical single string struct table uint8 uint16 uint32 uint64", "true false pi inf nan NaN Inf eps i j",
     "abs axis ceil disp eye figure find floor fprintf hold length linspace max mean min num2str numel ones plot rand randn repmat reshape size sort sprintf sqrt sum title xlabel ylabel zeros",
     "% #", "%{", "%}", "^if ^elseif ^else ^for ^parfor ^while ^function ^switch ^case ^otherwise ^try ^catch ^classdef ^methods ^properties", "end else elseif case otherwise catch"},
    {"mermaid", "Mermaid", "mmd", ".mmd .mermaid", Generic, TwoSpaces | NoSingleQuote,
     "activate actor alt and autonumber class classDef classDiagram click dateFormat deactivate direction else end erDiagram flowchart gantt gitGraph graph journey link linkStyle loop "
     "mindmap note opt over par participant pie quadrantChart rect section sequenceDiagram state stateDiagram stateDiagram-v2 style subgraph timeline title",
     "TB TD BT RL LR", "", "", "%%", "", "", "^subgraph ^loop ^alt ^opt ^par ^else ^and", "end else and"},
    {"meson", "Meson", "", "meson.build meson_options.txt meson.options", Generic, TripleSingle,
     "and break continue elif else endforeach endif foreach if in not or", "", "true false",
     "configuration_data configure_file custom_target declare_dependency dependency error executable files find_program get_option import include_directories install_data install_headers library message meson option project run_command shared_library static_library subdir subproject test",
     "#", "", "", "^if ^elif ^else ^foreach", "endif elif else endforeach"},
    {"metal", "Metal", "msl", ".metal", Generic, HashPreproc | CFamily, CPP_KEYWORDS " kernel vertex fragment device constant threadgroup thread",
     CPP_TYPES " half uint uchar ushort float2 float3 float4 float4x4 float3x3 half2 half3 half4 uint2 uint3 texture2d sampler", "true false nullptr",
     "clamp cross dot fract length mix normalize saturate smoothstep step", "//", "/*", "*/"},
    {"mips", "MIPS / RISC-V", "riscv", ".mips .riscv", Generic, NoCase | Labels | FirstWord | DotDirective | DollarVars, "", "zero ra sp gp tp t0 t1 t2 t3 t4 t5 t6 s0 s1 s2 s3 s4 s5 s6 s7 a0 a1 a2 a3 a4 a5 a6 a7 v0 v1", "", "", "#", "", ""},
    {"modelica", "Modelica", "mo", ".mo .mos", Generic, PascalTypes,
     "algorithm and annotation block break class connect connector constant constrainedby der discrete each else elseif elsewhen encapsulated end enumeration equation expandable extends external final flow for function if import impure in initial inner input loop model not operator or outer output package parameter partial protected public pure record redeclare replaceable return stream then type when while within",
     "Boolean Integer Real String", "true false", "", "//", "/*", "*/", "$then $loop $else ^equation ^algorithm ^model ^class ^block ^function ^record ^package", "end else elseif equation algorithm"},
    {"move", "Move", "", ".move", Generic, CFamily | Annotations, "abort acquires as break const continue copy else entry enum friend fun has if invariant let loop match module move mut native public return script spec struct use while",
     "address bool signer u8 u16 u32 u64 u128 u256 vector", "true false", "", "//", "/*", "*/"},
    {"nginx", "Nginx", "nginxconf", "nginx.conf .nginx .nginxconf .nginx.conf", Generic, FirstWord | DollarVars | DollarInterp | HashWordStart, "", "", "on off", "", "#", "", ""},
    {"nim", "Nim", "nimrod", ".nim .nims .nimble", Generic, TwoSpaces | Triple | StringPrefix | PascalTypes | ColonIndent | Nested | CharQuotes,
     "addr and as asm bind block break case cast concept const continue converter defer discard distinct div do elif else end enum "
     "except export finally for from func if import in include interface is isnot iterator let macro method mixin mod nil not "
     "notin object of or out proc ptr raise ref return shl shr static template try tuple type using var when while xor yield",
     "array bool byte char cstring float float32 float64 int int8 int16 int32 int64 openArray seq set string uint uint8 void", "true false nil",
     "echo len add inc dec high low newSeq result assert", "#", "#[", "]#", "$= $object $enum ^type ^var ^let ^const ^import", "else elif except finally of"},
    {"ninja", "Ninja", "", ".ninja", Generic, FirstWord | DollarVars | KeyEquals | TwoSpaces | NoSingleQuote, "build default include pool rule subninja", "", "", "", "#", "", ""},
    {"nix", "Nix", "", ".nix", Generic, TwoSpaces | DollarBrace | NixStrings | MultiStrings | NoSingleQuote | DashIdents | KeyEquals,
     "assert else if in inherit let or rec then with", "", "true false null", "builtins import map toString fetchurl fetchFromGitHub mkDerivation throw abort", "#", "/*", "*/"},
    {"nsis", "NSIS", "", ".nsi .nsh", Generic, NoCase | FirstWord | DollarVars | DollarInterp | BangDirectives, "function functionend section sectionend sectiongroup sectiongroupend page var", "", "true false on off", "", "; #", "/*", "*/", "^function ^section", "functionend sectionend"},
    {"objective-c", "Objective-C", "objc objectivec obj-c objective-c++", ".mm .m", Generic, HashPreproc | CFamily | Annotations | PrintfFmt,
     C_KEYWORDS " in out self super nonatomic strong weak copy assign retain readonly readwrite atomic nullable nonnull class delete new namespace private public template this try catch throw using",
     C_TYPES " id instancetype BOOL SEL IMP Class NSString NSArray NSDictionary NSNumber NSObject NSInteger NSUInteger CGFloat", "YES NO nil Nil NULL true false", "NSLog alloc init", "//", "/*", "*/"},
    {"ocaml", "OCaml", "ml", ".ml .mli .mll .mly .eliom", Generic, TwoSpaces | PascalTypes | PrimeIdents | CharQuotes | Nested | MultiStrings,
     "and as assert asr begin class constraint do done downto else end exception external for fun function functor if in include inherit "
     "initializer land lazy let lor lsl lsr lxor match method mod module mutable new nonrec object of open or private rec sig struct then to try type val virtual when while with",
     "array bool bytes char exn float int int32 int64 list option ref string unit", "true false None Some Ok Error",
     "print_endline print_string print_int printf failwith raise ignore fst snd not List Array String Hashtbl Printf", "", "(*", "*)", "$= $-> $then $else $begin $struct $sig $do $with $in", "end done"},
    {"odin", "Odin", "", ".odin", Generic, TabIndent | BacktickMulti | Annotations | Nested | PascalTypes,
     "asm auto_cast bit_set break case cast context continue defer distinct do dynamic else enum fallthrough for foreign if import in map matrix not_in or_else or_return package proc return struct switch transmute typeid union using when where",
     "any b8 b16 b32 b64 bool byte cstring f16 f32 f64 i8 i16 i32 i64 i128 int rawptr rune string u8 u16 u32 u64 u128 uint uintptr", "true false nil", "append len cap make new delete free size_of", "//", "/*", "*/"},
    {"opencl", "OpenCL", "", ".cl .ocl", Generic, HashPreproc | CFamily, C_KEYWORDS " __kernel kernel __global global __local local __constant constant __private private",
     C_TYPES " float2 float3 float4 float8 float16 int2 int4 uint uchar image2d_t sampler_t", "NULL true false", "get_global_id get_local_id get_global_size barrier", "//", "/*", "*/"},
    {"openscad", "OpenSCAD", "scad", ".scad", Generic, DollarVars, "assert each echo else for function if include intersection_for let module use", "", "true false undef PI",
     "circle color cube cylinder difference hull import intersection linear_extrude minkowski mirror offset polygon polyhedron projection rotate rotate_extrude scale sphere square surface text translate union", "//", "/*", "*/"},
    {"org", "Org mode", "orgmode", ".org", ProseText, Prose, "", "", "", "", "#", "", ""},
    {"pascal", "Pascal / Delphi", "delphi objectpascal freepascal", ".pas .pp .dpr .dpk .lpr .lfm .dfm", Generic, TwoSpaces | NoCase | NoEscapes,
     "absolute abstract and array as asm begin case class const constructor destructor div do downto else end except exports external "
     "file finalization finally for forward function goto if implementation in inherited initialization inline interface is label "
     "library mod nil not object of on operator or out overload override packed private procedure program property protected public "
     "published raise read record repeat resourcestring set shl shr string then threadvar to try type unit until uses var virtual while with write xor",
     "ansistring boolean byte cardinal char double extended int64 integer longint pointer real shortint single smallint tobject variant widestring word", "true false nil",
     "writeln write readln read length copy pos inttostr strtoint showmessage free create assigned inc dec setlength", "//", "{ (*", "} *)",
     "$begin $then $do $else $of $repeat $record $try $except $finally $class ^var ^const ^type ^uses", "end until else except finally begin"},
    {"perl", "Perl", "pl pm", ".pl .pm .pod .t .psgi .cgi cpanfile Makefile.PL", Generic, DollarVars | DollarInterp | AtVars | PercentWords | RegexLit | Heredoc | Pod | MultiStrings | PrintfFmt | PerlQuotes,
     "and cmp continue do else elsif eq eval for foreach ge given gt if last le local lt my ne next no not or our package redo require return "
     "sub unless until use when while x xor BEGIN END __PACKAGE__ __DATA__ __END__",
     "", "undef STDIN STDOUT STDERR", "bless chomp chop close defined delete die each exists grep join keys lc length map open ord pop print printf push qw ref reverse say scalar shift sort splice split sprintf substr uc unshift values wantarray warn", "#", "", ""},
    {"php", "PHP", "php3 php4 php5 php8 phtml", ".php .php3 .php4 .php5 .php7 .php8 .phtml .phps .hack artisan", Php, Common | DollarVars | DollarInterp | PhpTags | PascalTypes | MultiStrings | Heredoc | HashAttr,
     "abstract and array as break callable case catch class clone const continue declare default do echo else elseif "
     "empty enddeclare endfor endforeach endif endswitch endwhile enum extends final finally fn for foreach function "
     "global goto if implements include include_once instanceof insteadof interface isset list match namespace new or "
     "parent print private protected public readonly require require_once return self static switch throw trait try unset use var "
     "while xor yield",
     "int float bool string void mixed object iterable never", "true false null TRUE FALSE NULL PHP_EOL",
     "count strlen str_replace substr explode implode array_map array_filter array_merge array_keys array_values in_array sprintf printf var_dump print_r json_encode json_decode "
     "file_get_contents file_put_contents preg_match preg_replace trim strtolower strtoupper is_null is_array date time header",
     "// #", "/*", "*/"},
    {"plantuml", "PlantUML", "puml uml", ".puml .plantuml .iuml .pu .wsd", Generic, TwoSpaces | Annotations | BangDirectives | NoSingleQuote,
     "abstract activate actor also alt annotation as autonumber boundary box break class cloud component control database deactivate else elseif end endif endwhile entity enum extends "
     "fork group hide if implements interface left loop node note object of opt over package par participant partition queue rectangle ref repeat right skinparam start state stop then title together top usecase while",
     "", "true false", "", "'", "/'", "'/"},
    {"po", "PO (gettext)", "gettext pot", ".po .pot", Generic, NoSingleQuote | PrintfFmt, "msgid msgstr msgctxt msgid_plural domain", "", "", "", "#", "", ""},
    {"postscript", "PostScript", "ps eps", ".ps .eps", Generic, NoSingleQuote, "begin bind copy currentpoint def dict dup end exch exec exit for forall if ifelse index load loop pop repeat roll stop", "", "true false null",
     "arc closepath curveto fill findfont gsave grestore lineto moveto newpath rlineto rmoveto rotate scale scalefont setfont setgray setlinewidth setrgbcolor show showpage stroke translate", "%", "", ""},
    {"powershell", "PowerShell", "ps1 pwsh ps psm1 psd1", ".ps1 .psm1 .psd1 .pssc", Generic, Common | NoCase | DollarVars | DollarInterp | DashIdents | NoEscapes | MultiStrings,
     "begin break catch class continue data define do dynamicparam else elseif end enum exit filter finally for foreach "
     "from function hidden if in param process return static switch throw trap try until using var while",
     "", "", "write-host write-output write-error get-childitem get-content set-content get-process stop-process get-service new-item remove-item copy-item move-item test-path "
     "join-path split-path select-object where-object foreach-object sort-object invoke-webrequest invoke-restmethod import-module start-process convertto-json convertfrom-json read-host", "#", "<#", "#>"},
    {"prisma", "Prisma", "", ".prisma", Generic, TwoSpaces | Annotations, "datasource enum generator model type view", "BigInt Boolean Bytes DateTime Decimal Float Int Json String", "true false", "autoincrement now uuid cuid env", "//", "", ""},
    {"prolog", "Prolog", "swipl", ".prolog .plt", Generic, Nested, "is mod rem dynamic discontiguous module use_module initialization not", "", "true false fail nil",
     "append assert asserta assertz atom findall format forall length listing member nl print read retract write writeln", "%", "/*", "*/", "$:- $-->", ""},
    {"protobuf", "Protocol Buffers", "proto proto3", ".proto", Generic, TwoSpaces, "edition enum extend extensions import map max message oneof option optional package public repeated required reserved returns rpc service stream syntax to weak",
     "bool bytes double fixed32 fixed64 float int32 int64 sfixed32 sfixed64 sint32 sint64 string uint32 uint64", "true false", "", "//", "/*", "*/"},
    {"pug", "Pug", "jade", ".pug .jade", Generic, TwoSpaces | FirstWord | HashInterp | BacktickMulti | KeyEquals, "append block case default doctype each else extends for if in include mixin prepend unless when while", "", "true false null", "", "//- //", "", ""},
    {"puppet", "Puppet", "", ".epp", Generic, TwoSpaces | DollarVars | DollarInterp | RegexLit | PascalTypes, "and application case class contain default define else elsif function if import in inherits node or plan realize tag type undef unless", "", "true false undef present absent", "", "#", "", ""},
    {"purescript", "PureScript", "purs", ".purs", Generic, TwoSpaces | PascalTypes | PrimeIdents | Triple | Nested, "ado as case class data derive do else false forall foreign hiding if import in infix infixl infixr instance let module newtype of then true type where", "Array Boolean Char Int Number String Effect Maybe Either", "true false Nothing Just Left Right", "log map pure bind show", "--", "{-", "-}", "$where $do $of $= $let", ""},
    {"python", "Python", "py py3 python3 gyp pyw", ".py .pyw .pyi .py3 .gyp .gypi .rpy .wsgi SConstruct SConscript Snakefile .smk wscript", Generic, Common | PascalTypes | Annotations | Triple | TripleSingle | StringPrefix | ColonIndent | PrintfFmt,
     "and as assert async await break case class continue def del elif else except finally for from global if import in "
     "is lambda match nonlocal not or pass raise return self cls try while with yield",
     "int float str bool list dict set tuple bytes bytearray frozenset object complex Exception ValueError TypeError KeyError IndexError RuntimeError", "True False None NotImplemented Ellipsis __name__ __file__ __main__",
     "print len range open type isinstance issubclass super enumerate zip map filter sorted reversed sum min max abs round any all input repr iter next "
     "getattr setattr hasattr callable format id hash hex bin ord chr vars dir staticmethod classmethod property __init__ __str__ __repr__ __len__ __enter__ __exit__ append extend join split strip",
     "#", "", "", "", "else elif except finally"},
    {"qmake", "qmake", "", ".pro .pri .prf", Generic, DollarVars | FirstWord | HashWordStart | NoSingleQuote, "else for if", "", "true false", "contains count error exists greaterThan include isEmpty load message qtHaveModule requires warning win32 unix macx linux", "#", "", ""},
    {"qml", "QML", "", ".qml .qmltypes", Generic, PascalTypes | BacktickMulti | RegexLit | KeyColon, JS_KEYWORDS " alias component enum on pragma property readonly required signal", "bool color date double int real rect size string url variant var list", "true false null undefined NaN Infinity parent",
     "console Qt anchors onClicked onCompleted id width height visible text color font", "//", "/*", "*/"},
    {"r", "R", "rscript", ".r .rprofile .rhistory", Generic, Common | TwoSpaces | MultiStrings, "if else repeat while function for in next break return library require", "",
     "TRUE FALSE NULL NA Inf NaN", "print paste paste0 c list data.frame matrix length nrow ncol names head tail summary str mean median sd sum min max apply lapply sapply plot ggplot aes read.csv write.csv seq rep factor subset merge",
     "#", "", ""},
    {"racket", "Racket", "rkt", ".rkt .rktl .rktd", Generic, LispLike | NoSingleQuote | MultiStrings | Nested,
     "and begin case class cond define define-struct define-syntax define-syntax-rule define-values delay do else for for/fold for/list if lambda let let* let-values letrec match module "
     "or parameterize provide quote raise require send set! struct syntax-case syntax-rules test-case unless when with-handlers",
     "", "#t #f null empty", "car cdr cons list map filter foldl foldr append length displayln printf format vector hash hash-ref string-append first rest", ";", "#|", "|#"},
    {"raku", "Raku", "perl6", ".raku .rakumod .p6 .pm6", Generic, DollarVars | DollarInterp | AtVars | RegexLit | Pod | MultiStrings | PascalTypes,
     "and class constant do does else elsif enum eq for gather given grammar has if is last loop method module multi my ne next no not or our proto regex repeat return returns role rule self start sub submethod subset supply take token try unit unless until use when whenever where while with without",
     "Any Array Bool Hash Int List Num Rat Str", "True False Nil", "say put print map grep sort push join split", "#", "", ""},
    {"razor", "Razor", "cshtml", ".cshtml .razor", Markup, Templates | AtDirectives, HTML_TAGS, HTML_ATTRS, "", "", "", "@*", "*@"},
    {"reason", "Reason / ReScript", "rescript re res", ".re .rei .res .resi", Generic, TwoSpaces | PascalTypes | BacktickMulti | Annotations | Jsx | CharQuotes | Nested, "and as assert async await class constraint else exception external for fun if in include inherit lazy let module mutable new nonrec object of open private rec sig struct switch to try type val virtual when while with",
     "array bool char float int list option string unit", "true false None Some Ok Error", "", "//", "/*", "*/"},
    {"rego", "Rego", "opa", ".rego", Generic, TabIndent | BacktickMulti, "as contains default else every if import in not package some with", "", "true false null input data", "count sum max min sprintf startswith endswith trace", "#", "", ""},
    {"restructuredtext", "reStructuredText", "rst rest", ".rst", ProseText, Prose, "", "", "", "", "..", "", ""},
    {"robot", "Robot Framework", "robotframework", ".robot .resource", Generic, DollarVars | AtVars | StarSections | HashWordStart | NoSingleQuote, "IF ELSE END FOR IN RANGE WHILE TRY EXCEPT FINALLY RETURN BREAK CONTINUE Library Resource Variables Documentation", "", "", "", "#", "", ""},
    {"ruby", "Ruby", "rb gemfile rake", ".rb .rbw .rake .gemspec .ru .podspec .jbuilder .builder .thor Gemfile Rakefile Vagrantfile Podfile Fastfile Appfile Brewfile Guardfile Capfile .irbrc .pryrc", Generic, Common | TwoSpaces | RubyLike | PascalTypes,
     "BEGIN END alias and begin break case class def defined do else elsif end ensure for if in module next not or redo "
     "rescue retry return self super then undef unless until when while yield",
     "", "true false nil __FILE__", "puts print p pp require require_relative include extend attr_accessor attr_reader attr_writer private protected public lambda "
     "proc raise loop each map select reject reduce inject new initialize to_s to_i to_a join split freeze",
     "#", "", "", "^if ^unless ^while ^until ^for ^def ^class ^module ^case ^begin ^else ^elsif ^when ^in ^rescue ^ensure $do $| $begin $then", "end else elsif when rescue ensure"},
    {"rust", "Rust", "rs", ".rs .ron", Generic, Common | CFamily | RustLike | MultiStrings | Nested | BraceFmt,
     "as async await break const continue crate dyn else enum extern fn for if impl in let loop match mod move mut pub "
     "ref return self Self static struct super trait type union unsafe use where while",
     "i8 i16 i32 i64 i128 isize u8 u16 u32 u64 u128 usize f32 f64 bool char str String Vec Option Result Box Rc Arc RefCell HashMap HashSet", "true false None Some Ok Err",
     "println eprintln print format vec panic assert assert_eq todo unimplemented unreachable unwrap expect clone iter into_iter collect map filter push len to_string into from new default derive", "//",
     "/*", "*/"},
    {"sas", "SAS", "", ".sas", Generic, NoCase | NoEscapes | StarComment | PercentWords, "array by cards class data datalines delete do drop else end format from group having if in input keep label length libname merge model output proc quit rename retain return run select set table tables then title to until update value var when where while", "", "", "means freq print sort sql reg glm sum mean n put", "", "/*", "*/", "^data ^proc $do", "run end quit"},
    {"sass", "Sass (indented)", "", ".sass", Css, TwoSpaces | SlashComments, CSS_PROPS, CSS_VALUES, "", "use forward mixin include extend function return if else for each while media import", "//", "/*", "*/"},
    {"scala", "Scala", "sc", ".scala .sc .sbt", Generic, TwoSpaces | CFamily | Annotations | Triple | DollarInterp | Nested | CharQuotes,
     "abstract case catch class def derives do else end enum export extends extension final finally for forSome given if implicit import inline "
     "infix lazy match new object opaque open override package private protected return sealed super then this throw trait transparent try type using val var while with yield",
     "Any AnyRef Array Boolean Byte Char Double Either Float Future Int List Long Map Nothing Option Seq Set Short String Unit Vector", "true false null None Some Nil Left Right",
     "println print map flatMap filter foldLeft foreach mkString require", "//", "/*", "*/"},
    {"scheme", "Scheme", "scm guile", ".scm .ss .sld .sls .guile", Generic, LispLike | NoSingleQuote | MultiStrings | Nested, "and begin call-with-current-continuation call/cc case cond define define-library define-module define-record-type define-syntax delay do else export guard if import lambda let let* let-syntax let-values letrec letrec* or parameterize quasiquote quote set! syntax-rules unless unquote use-modules when",
     "", "#t #f", "car cdr cons list map for-each append length display newline vector string-append apply null? pair? eq? equal? not", ";", "#|", "|#"},
    {"scss", "SCSS", "", ".scss", Css, Common | TwoSpaces | SlashComments, CSS_PROPS, CSS_VALUES, "", "use forward mixin include extend function return if else for each while media import supports keyframes", "//", "/*", "*/"},
    {"sed", "sed", "", ".sed", Generic, NoSingleQuote | RegexLit, "", "", "", "", "#", "", ""},
    {"shaderlab", "ShaderLab", "unity", ".shader", Generic, HashPreproc, "BindChannels Blend Category CGINCLUDE CGPROGRAM ColorMask Cull ENDCG ENDHLSL Fallback GrabPass HLSLINCLUDE HLSLPROGRAM Lighting LOD Pass Properties Shader Stencil SubShader Tags UsePass ZTest ZWrite "
     "break const continue discard do else for if in inout out return static struct uniform while",
     "2D 3D Color Cube Float Int Range Vector bool int uint float half fixed void float2 float3 float4 float4x4 half2 half3 half4 fixed2 fixed3 fixed4 sampler2D", "On Off true false", "abs clamp cross dot frac lerp max min mul normalize pow saturate sin smoothstep sqrt step tex2D UnityObjectToClipPos", "//", "/*", "*/"},
    {"smalltalk", "Smalltalk", "st pharo", ".st", Generic, NoEscapes | PascalTypes | MultiStrings | QuoteComments, "self super thisContext", "", "true false nil", "new ifTrue ifFalse whileTrue do collect select show cr", "", "", ""},
    {"solidity", "Solidity", "sol", ".sol", Generic, CFamily, "abstract anonymous as assembly break calldata catch constant constructor continue contract delete do else emit enum error event external fallback final for function if immutable import indexed interface internal is library mapping memory modifier new override payable pragma private public pure receive return returns revert storage struct super this throw try type unchecked using view virtual while",
     "address bool byte bytes bytes4 bytes20 bytes32 fixed int int128 int256 string ufixed uint uint8 uint16 uint32 uint64 uint112 uint128 uint160 uint256", "true false wei gwei ether seconds minutes hours days weeks", "abi block keccak256 msg require assert selfdestruct tx transfer push", "//", "/*", "*/"},
    {"sparql", "SPARQL", "rq", ".rq .sparql", Generic, NoCase | DollarVars | QuestionVars, "a as asc ask base bind by clear construct delete desc describe distinct drop exists filter from graph group having in insert limit load minus named not offset optional order prefix reduced select service silent union using values where with", "", "true false", "bound count datatype iri isuri lang langmatches max min regex str strlen sum", "#", "", ""},
    {"sql", "SQL", "mysql postgresql postgres psql sqlite plsql tsql mssql mariadb plpgsql", ".sql .ddl .dml .psql .pgsql .pls .plsql .pks .pkb .tsql .mysql .hql .cql", Generic, Common | NoCase | BacktickLine | NoEscapes | MultiStrings | AtVars,
     "add after all alter analyze and as asc before begin between by call cascade case check collate column commit conflict constraint create cross current "
     "database declare default delete desc distinct do drop each else elsif end except execute exists explain fetch first for foreign from full function generated grant group having if ignore ilike in index inner "
     "insert instead intersect into is join key language last lateral left like limit loop materialized merge natural not nothing null nulls offset on only or order outer over partition "
     "pragma primary privileges procedure raise recursive references replace restrict return returning returns revoke right rollback row rows savepoint schema select sequence set table temporary then to top transaction "
     "trigger truncate union unique update use using vacuum values view when where while window with",
     "int integer bigint smallint tinyint mediumint varchar nvarchar char nchar text ntext date datetime datetime2 timestamp timestamptz time interval boolean bool bit float real "
     "double precision decimal numeric money serial bigserial blob bytea clob uuid json jsonb xml array enum varbinary number varchar2",
     "true false unknown", "count sum avg min max cast coalesce nullif now concat lower upper length round abs trim substring replace extract date_trunc row_number rank dense_rank lag lead current_timestamp current_date getdate isnull ifnull string_agg group_concat array_agg json_agg to_char to_date", "--", "/*", "*/",
     "^begin $begin $then $loop", "end else elsif"},
    {"sshconfig", "SSH config", "ssh_config", "ssh_config sshd_config .ssh/config", Generic, NoCase | FirstWord | NoSingleQuote, "", "", "yes no", "", "#", "", ""},
    {"sml", "Standard ML", "smlnj", ".sml .fun", Generic, PascalTypes | PrimeIdents | Nested, "abstype and andalso as case datatype do else end exception fn fun functor handle if in include infix infixr let local nonfix of op open orelse raise rec sharing sig signature struct structure then type val where while with withtype", "bool char int list real string unit", "true false nil NONE SOME", "print map foldl foldr length hd tl rev", "", "(*", "*)"},
    {"starlark", "Starlark / Bazel", "bazel bzl", ".bzl .bazel .star BUILD WORKSPACE Tiltfile BUCK", Generic, Triple | TripleSingle | StringPrefix | ColonIndent, "and break continue def elif else for if in lambda load not or pass return", "", "True False None", "cc_binary cc_library cc_test depset dict fail glob len list print provider py_binary py_library range rule select str struct", "#", "", "", "", "else elif"},
    {"stata", "Stata", "", ".do .ado", Generic, StarComment | DollarVars | Triple | NoSingleQuote, "by capture cd clear do else end exit file foreach forvalues gen generate global if import in keep local log merge drop egen noisily preserve program quietly regress rename replace restore save set sort sum summarize tabulate use using while xtreg", "byte double float int long str strL", "", "", "//", "/*", "*/"},
    {"stylus", "Stylus", "styl", ".styl .stylus", Css, TwoSpaces | SlashComments, CSS_PROPS, CSS_VALUES, "", "import media extend require", "//", "/*", "*/"},
    {"svelte", "Svelte", "", ".svelte", Markup, Templates | BraceTemplates, HTML_TAGS, HTML_ATTRS " bind:value bind:this on:click on:input on:submit class: transition: use:", "", "", "", "<!--", "-->"},
    {"swift", "Swift", "", ".swift .swiftinterface", Generic, Common | CFamily | Annotations | Triple | ParenInterp | Nested,
     "actor any associatedtype async await break case catch class continue convenience default defer deinit do dynamic else "
     "enum extension fallthrough fileprivate final for func get guard if import in init inout internal is lazy let macro mutating "
     "nonisolated nonmutating open operator override package precedencegroup private protocol public repeat required rethrows return self Self set some static "
     "struct subscript super switch throw throws try typealias unowned var weak where while willSet didSet",
     "Int Double Float Bool String Character Array Dictionary Set Optional Void Any AnyObject Error Result Data Date URL View Text", "true false nil", "print append count map filter reduce forEach fatalError", "//", "/*",
     "*/"},
    {"systemverilog", "SystemVerilog", "sv", ".sv .svh", Generic, TwoSpaces | BacktickDirective | PostQuote | DollarVars,
     "alias always always_comb always_ff always_latch and assert assign assume automatic begin bind break buf case casex casez class clocking const constraint continue cover covergroup coverpoint default defparam disable do edge else end endcase endclass endclocking endfunction endgenerate endinterface endmodule endpackage endproperty endsequence endtask enum export extends extern final for force foreach forever fork function generate genvar if iff import initial inout input inside interface join localparam modport module nand negedge new nor not null or output package parameter posedge priority program property protected pure rand randc release repeat return sequence static struct super switch task this throughout timeprecision timeunit typedef union unique virtual void wait while with xnor xor",
     "bit byte int integer logic longint real reg shortint signed string supply0 supply1 time tri unsigned wire", "", "", "//", "/*", "*/", "$begin ^module ^class ^package ^interface ^function ^task ^case ^generate", "end endmodule endclass endpackage endinterface endfunction endtask endcase endgenerate"},
    {"tcl", "Tcl", "tk expect", ".tcl .tk .itcl .exp .xdc .sdc", Generic, DollarVars | DollarInterp | MultiStrings | NoSingleQuote | HashWordStart, "after append array break case catch continue else elseif eval exit expr for foreach global if incr namespace package proc return set source switch then trace unset uplevel upvar variable vwait while", "", "true false on off", "puts gets open close read lindex list llength lappend lsort regexp regsub string split join format info button label pack grid", "#", "", ""},
    {"thrift", "Thrift", "", ".thrift", Generic, TwoSpaces, "const cpp_include enum exception extends include namespace oneway optional required service struct throws typedef union", "binary bool byte double i8 i16 i32 i64 list map set string void", "true false", "", "// #", "/*", "*/"},
    {"toml", "TOML", "", ".toml Cargo.lock poetry.lock uv.lock Pipfile pdm.lock", Ini, Common | Triple | TripleSingle, "", "", "true false inf nan", "", "#", "", ""},
    {"turtle", "Turtle / RDF", "ttl rdf n3", ".ttl .n3 .nt .trig", Generic, Triple | Annotations, "a prefix base PREFIX BASE", "", "true false", "", "#", "", ""},
    {"typescript", "TypeScript", "ts tsx mts cts deno", ".ts .tsx .mts .cts", Generic, Common | PascalTypes | BacktickMulti | Annotations | RegexLit | Jsx,
     "abstract as asserts async await break case catch class const continue debugger declare default delete do else enum export "
     "extends finally for from function get if implements import in infer instanceof interface is keyof let module "
     "namespace new of override private protected public readonly return satisfies set static super switch this throw "
     "try type typeof unique var void while with yield",
     "string number boolean any unknown never object symbol bigint Record Partial Required Readonly Pick Omit Exclude Extract ReturnType Awaited", "true false null undefined NaN Infinity",
     JS_BUILTINS, "//", "/*", "*/"},
    {"typst", "Typst", "typ", ".typ", ProseText, TwoSpaces | Prose, "", "", "", "", "//", "/*", "*/"},
    {"v", "V", "vlang", ".vv", Generic, TabIndent | PascalTypes | DollarInterp | MultiStrings | BacktickLine | Annotations, "as asm assert atomic break const continue defer else enum fn for go goto if import in interface is isnot lock match module mut none or pub return rlock select shared sizeof spawn static struct type typeof union unsafe volatile", "bool byte char f32 f64 i8 i16 i64 int map rune string u8 u16 u32 u64 voidptr", "true false none", "println print eprintln panic dump", "//", "/*", "*/"},
    {"vala", "Vala", "genie", ".vala .vapi", Generic, CFamily | HashPreproc | Triple, "abstract as async base break case catch class const construct continue default delegate delete do dynamic else ensures enum errordomain extern finally for foreach get if in inline interface internal is lock namespace new out override owned params private protected public ref requires return set signal sizeof static struct switch this throw throws try typeof unowned using value var virtual volatile weak while yield", "bool char double float int int64 long short size_t string uchar uint unichar void", "true false null", "print stdout", "//", "/*", "*/"},
    {"vb", "Visual Basic", "vbnet vba vbs vbscript visualbasic basic", ".vb .vbs .bas .frm .vba .ctl", Generic, NoCase | NoEscapes | NoSingleQuote | HashPreproc,
     "addhandler addressof alias and andalso as attribute byref byval call case catch class const continue ctype declare default delegate dim directcast do each else elseif end endif enum "
     "erase error event exit explicit finally for friend function get global gosub goto handles if implements imports in inherits interface is isnot let lib like loop me mod "
     "module mustinherit mustoverride mybase myclass namespace new next not of on operator option optional or orelse overloads overridable overrides paramarray partial preserve private property "
     "protected public raiseevent readonly redim resume return select set shadows shared static step stop strict structure sub synclock then throw to try trycast typeof until using wend when while with withevents xor",
     "boolean byte char currency date decimal double integer long object sbyte short single string uinteger ulong ushort variant", "true false nothing null empty",
     "msgbox inputbox cstr cint clng cdbl len left right mid instr replace split join trim ucase lcase format isnumeric isempty ubound lbound createobject range cells worksheets", "' rem", "", "",
     "$then ^for ^while ^do ^sub ^function ^private-sub ^private-function ^public-sub ^public-function ^public-class ^public-module ^class ^module ^select ^case ^with ^try ^catch ^finally ^else ^elseif", "end next loop wend else elseif case catch finally"},
    {"verilog", "Verilog", "", ".v .vh .vlg", Generic, TwoSpaces | BacktickDirective | PostQuote | DollarVars, "always and assign automatic begin buf case casex casez deassign default defparam disable edge else end endcase endfunction endgenerate endmodule endspecify endtask event for force forever fork function generate genvar if initial inout input join localparam module nand negedge nor not or output parameter posedge release repeat specify task wait while xnor xor", "integer real reg signed supply0 supply1 time tri unsigned wire", "", "", "//", "/*", "*/", "$begin ^module ^function ^task ^case ^generate", "end endmodule endfunction endtask endcase endgenerate"},
    {"vhdl", "VHDL", "", ".vhd .vhdl", Generic, TwoSpaces | NoCase | NoEscapes | PostQuote | CharQuotes, "abs access after alias all and architecture array assert attribute begin block body buffer bus case component configuration constant disconnect downto else elsif end entity exit file for function generate generic group guarded if impure in inertial inout is label library linkage literal loop map mod nand new next nor not null of on open or others out package port postponed procedure process pure range record register reject rem report return rol ror select severity shared signal sla sll sra srl subtype then to transport type unaffected units until use variable wait when while with xnor xor", "bit bit_vector boolean character integer natural positive real signed std_logic std_logic_vector std_ulogic string time unsigned", "true false", "rising_edge falling_edge to_integer to_unsigned resize", "--", "/*", "*/", "$is $then $begin $loop $else $generate ^process ^begin ^architecture ^port", "end else elsif begin when"},
    {"vim", "Vim script", "viml vimscript", ".vim .vimrc .gvimrc .ideavimrc .exrc", Generic, VimQuote | ColonVars, "abort augroup autocmd break call catch command const continue def echo echom echomsg else elseif endif endfor endfunction endtry endwhile enddef execute export filetype finally for function highlight if import in inoremap let map nmap nnoremap noremap normal onoremap plug return runtime set setlocal silent source syntax throw tnoremap try unlet vim9script vmap vnoremap while xnoremap",
     "", "v:true v:false on off", "expand exists has empty len get printf split join substitute getline setline line col bufnr winnr", "\"", "", "", "^if ^else ^elseif ^for ^while ^function ^function! ^def ^try ^catch ^augroup", "endif else elseif endfor endwhile endfunction enddef endtry catch finally"},
    {"vue", "Vue", "", ".vue", Markup, Common | TwoSpaces | Templates, HTML_TAGS, HTML_ATTRS " v-if v-else v-else-if v-for v-model v-bind v-on v-show v-slot v-html v-text :key :class :style @click @input @change @submit", "", "", "", "<!--", "-->"},
    {"wasm", "WebAssembly text", "wat wast", ".wat .wast", Generic, LispLike | DollarVars | NoSingleQuote | Nested, "block br br_if call data elem else end export func global if import local loop memory module mut offset param result return start table then type unreachable", "f32 f64 i32 i64 funcref externref", "", "", ";;", "(;", ";)"},
    {"wgsl", "WGSL", "webgpu", ".wgsl", Generic, Annotations | Nested, "alias break case const const_assert continue continuing default diagnostic discard else enable fn for if let loop override requires return struct switch var while uniform storage read write read_write workgroup private function", "bool f16 f32 i32 u32 vec2 vec3 vec4 vec2f vec3f vec4f vec2u vec3u vec4u mat2x2 mat3x3 mat4x4 mat3x3f mat4x4f array atomic ptr sampler texture_2d texture_depth_2d texture_storage_2d", "true false", "abs clamp cos cross distance dot exp floor fract length max min mix normalize pow reflect round saturate select sin smoothstep sqrt step textureSample textureLoad textureStore transpose", "//", "/*", "*/"},
    {"wolfram", "Wolfram Language", "mathematica wl", ".wl .wls", Generic, PascalTypes | Nested | NoSingleQuote, "", "", "True False None Null All Automatic Infinity Pi E I", "Table Map Apply Module Block With If Do For While Which Switch Plot Solve Print Function Select Sort Total Length Range", "", "(*", "*)"},
    {"xml", "XML", "svg xaml plist xsl xslt rss atom csproj axml resx",
     ".xml .svg .xaml .axaml .plist .xsl .xslt .xsd .wsdl .rss .atom .csproj .vbproj .fsproj .vcxproj .vcxproj.filters .slnx .props .targets .nuspec .resx .axml .ui .qrc .kml .gpx .tmx .tei .dtd .ent .mml .xul .rdf .owl "
     ".iml .fxml .glade .metainfo .appdata .storyboard .xib .config .manifest .jnlp .opf .ncx .xspf .dae .drawio .musicxml .ditamap .dita .launch .urdf .sdf .xacro .wxl .rng .sch .tmLanguage .tmTheme pom.xml",
     Markup, Common, "", "", "", "", "", "<!--", "-->"},
    {"yaml", "YAML", "yml",
     ".yaml .yml .clang-format .clang-tidy .clangd .cff .sublime-syntax .yamllint .eyaml .raml .meta .unity .prefab .asset .mat .controller .anim yarn.lock .gemrc .ksy .cwl",
     Yaml, Common | TwoSpaces, "", "", "true false null yes no on off", "", "#", "", "", "$:", ""},
    {"yara", "YARA", "yar", ".yar .yara", Generic, DollarVars | RegexLit, "all and any ascii at base64 condition contains endswith entrypoint filesize for fullword global icontains import in include matches meta nocase none not of or private rule startswith strings them wide xor", "int8 int16 int32 uint8 uint16 uint32", "true false", "", "//", "/*", "*/"},
    {"zig", "Zig", "", ".zig .zon", Generic, PascalTypes | Annotations | BraceFmt, "addrspace align allowzero and anyframe anytype asm async await break callconv catch comptime const continue defer else enum errdefer error export extern fn for if inline linksection noalias noinline nosuspend opaque or orelse packed pub resume return struct suspend switch test threadlocal try union unreachable usingnamespace var volatile while", "anyerror anyopaque bool c_int c_char comptime_float comptime_int f16 f32 f64 f128 i8 i16 i32 i64 i128 isize noreturn type u8 u16 u32 u64 u128 usize void", "true false null undefined", "std print import", "//", "", ""},
};

#undef C_KEYWORDS
#undef C_TYPES
#undef C_BUILTINS
#undef CPP_KEYWORDS
#undef CPP_TYPES
#undef JS_KEYWORDS
#undef JS_BUILTINS
#undef HTML_TAGS
#undef HTML_ATTRS
#undef CSS_PROPS
#undef CSS_VALUES
#undef GLSL_TYPES
