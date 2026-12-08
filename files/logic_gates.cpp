// ============================================================================
// معمل البوابات المنطقية (C++)
// جداول الصحة للمتغيرات P, Q, R, S مع: AND, OR, NOT, XOR (⊕), IMPLIES (→),
// IFF (↔), NAND, NOR.
//
// تقدر تكتب رموز أو كلمات:
//   XOR:     ^   أو ⊕        IMPLIES: ->  أو →        IFF: <-> أو ↔
//   AND:     &   أو ∧ / AND  OR:      |   أو ∨ / OR   NOT: ! أو ¬ / NOT
// مثال: (P AND Q) -> (R OR S)
//
// البرنامج بيشتغل على 3 خطوات:
//   1) tokenize : يحوّل النص لقائمة رموز   "P AND Q" -> P, AND, Q
//   2) parse    : يبني شجرة التعبير من الرموز (مع احترام أولوية العمليات)
//   3) eval     : يحسب الشجرة لكل التوليفات الممكنة من T/F
//
// طريقة التشغيل: g++ -std=c++17 logic_gates.cpp -o gates && ./gates
// ============================================================================
#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <map>
#include <cctype>
#include <stdexcept>
using namespace std;

// المتغيرات المسموحة في التعبير فقط.
// ترتيب الحرف في السلسلة دي (P=0, Q=1, R=2, S=3) هو مكانه في مصفوفة "env".
const string VARS = "PQRS";

// بيحوّل القيمة المنطقية لحرف: true -> T ، false -> F (بدل 1/0 في الطباعة).
char tf(bool x) { return x ? 'T' : 'F'; }

// عقدة واحدة من شجرة التعبير.
// مثال: "P AND Q" الجذر فيها AND، والابن a = VAR(P) والابن b = VAR(Q).
struct Node {
    string op;                 // "VAR", "NOT", "AND", "OR", "XOR", "IMPLIES", "IFF", "NAND", "NOR"
    int var = -1;              // بتُستخدم لما op == "VAR" بس: من 0 لـ 3 يعني P..S
    shared_ptr<Node> a, b;     // الأبناء: NOT بتستخدم 'a' بس، والعمليات الثنائية بتستخدم 'a' و 'b'
};
using NodeP = shared_ptr<Node>;

// دالة الصحة لكل بوابة ليها مدخلين.
// ده المكان الوحيد اللي معنى كل بوابة متعرّف فيه.
bool applyOp(const string &op, bool a, bool b) {
    if (op == "AND") return a && b;
    if (op == "OR") return a || b;
    if (op == "XOR") return a != b;          // صح بس لما المدخلين مختلفين
    if (op == "IMPLIES") return !a || b;     // a -> b بتبقى غلط بس لما a=1 و b=0
    if (op == "IFF") return a == b;          // صح لما الطرفين متساويين
    if (op == "NAND") return !(a && b);
    if (op == "NOR") return !(a || b);
    throw runtime_error("unknown operation " + op);
}

// أولوية العمليات: الرقم الأكبر بيربط أقوى.
// يعني  P OR Q AND R  بتتقرا  P OR (Q AND R)  لأن AND (5) أقوى من OR (3).
const map<string, int> PREC = {{"IFF", 1}, {"IMPLIES", 2}, {"OR", 3}, {"NOR", 3},
                               {"XOR", 4}, {"AND", 5}, {"NAND", 5}};

// هل النص s فيه النص p بادئ بالظبط من الموضع i؟
bool startsWith(const string &s, size_t i, const string &p) { return s.compare(i, p.size(), p) == 0; }

// ---------------------------------------------------------------------------
// الخطوة 1: المحلل اللفظي (Tokenizer)
// بيحوّل النص الخام لرموز موحّدة، فمثلاً "->" و "=>" و "→"
// كلهم بيتحولوا لنفس الرمز "IMPLIES".
// ---------------------------------------------------------------------------
vector<string> tokenize(const string &s) {
    // الرمز -> الاسم الموحّد.
    // الترتيب مهم: الرموز الأطول لازم تيجي الأول، وإلا "<->" هتتقسم غلط
    // (مثلاً "->" تتطابق جواها) و "&&" هتتقرا "&" مرتين.
    static const vector<pair<string, string>> sym = {
        {"<->", "IFF"}, {"<=>", "IFF"}, {"↔", "IFF"}, {"->", "IMPLIES"}, {"=>", "IMPLIES"}, {"→", "IMPLIES"},
        {"&&", "AND"}, {"||", "OR"}, {"⊕", "XOR"}, {"∧", "AND"}, {"∨", "OR"}, {"¬", "NOT"},
        {"^", "XOR"}, {"&", "AND"}, {"|", "OR"}, {"!", "NOT"}, {"~", "NOT"}, {"(", "("}, {")", ")"}};
    vector<string> out;
    size_t i = 0;
    while (i < s.size()) {
        if (isspace((unsigned char)s[i])) { i++; continue; }   // تجاهل المسافات

        // جرّب كل الرموز المعروفة عند الموضع الحالي.
        bool matched = false;
        for (auto &p : sym)
            if (startsWith(s, i, p.first)) { out.push_back(p.second); i += p.first.size(); matched = true; break; }
        if (matched) continue;

        // غير كده، اقرا كلمة كاملة (P, Q, AND, nand, ...) وحوّلها لحروف كبيرة
        // عشان الإدخال مايفرقش بين الكبير والصغير.
        if (isalpha((unsigned char)s[i])) {
            string w;
            while (i < s.size() && isalpha((unsigned char)s[i])) w += toupper(s[i++]);
            out.push_back(w);
            continue;
        }
        throw runtime_error("Unknown symbol near: " + s.substr(i, 3));
    }
    return out;
}

// ---------------------------------------------------------------------------
// الخطوة 2: المحلل النحوي (Parser) بطريقة precedence climbing
// بيبني شجرة التعبير من الرموز.
//   atom() : بيقرا أصغر جزء  -> متغير، أو NOT x، أو ( ... )
//   expr() : بيقرا العمليات اللي بين الأجزاء مع احترام الأولوية
// ---------------------------------------------------------------------------
struct Parser {
    vector<string> t;   // الرموز
    size_t pos = 0;     // رقم الرمز الجاي اللي هيتقرا

    NodeP atom() {
        if (pos >= t.size()) throw runtime_error("Expression is incomplete");
        string tok = t[pos++];
        auto n = make_shared<Node>();

        // NOT بتطبّق على الجزء اللي بعدها علطول:  NOT P,  NOT (P AND Q)
        if (tok == "NOT") { n->op = "NOT"; n->a = atom(); return n; }

        // الأقواس: حلّل اللي جواها كتعبير جديد (أقل أولوية = 0).
        if (tok == "(") {
            auto e = expr(0);
            if (pos >= t.size() || t[pos] != ")") throw runtime_error("Missing closing parenthesis");
            pos++;   // استهلك القوس ")"
            return e;
        }

        // متغير: لازم يكون حرف واحد موجود في "PQRS".
        if (tok.size() == 1 && VARS.find(tok[0]) != string::npos) {
            n->op = "VAR"; n->var = VARS.find(tok[0]); return n;
        }
        throw runtime_error("Unexpected: " + tok);
    }

    // بيحلل العمليات اللي أولويتها >= minPrec.
    // الفكرة: كمّل توسيع 'left' طول ما العملية الجاية قوية كفاية.
    NodeP expr(int minPrec) {
        auto left = atom();
        while (pos < t.size() && PREC.count(t[pos]) && PREC.at(t[pos]) >= minPrec) {
            string op = t[pos++];
            int p = PREC.at(op);
            // العمليات العادية (left-associative) بتستخدم p+1
            // (يعني P AND Q AND R = (P AND Q) AND R).
            // أما IMPLIES فبتستخدم p، وده بيخليها right-associative:
            //   P -> Q -> R  =  P -> (Q -> R)
            auto right = expr(op == "IMPLIES" ? p : p + 1);
            auto n = make_shared<Node>();
            n->op = op; n->a = left; n->b = right;
            left = n;   // العقدة الجديدة بتبقى الطرف الأيسر للعملية الجاية
        }
        return left;
    }

    // نقطة البداية: حلّل الإدخال كله وتأكد إنه مفيش حاجة فاضلة.
    NodeP parse() {
        auto r = expr(0);
        if (pos < t.size()) throw runtime_error("Extra input: " + t[pos]);   // مثلاً "P Q" أو "P )"
        return r;
    }
};

// ---------------------------------------------------------------------------
// الخطوة 3: الحساب (Evaluation)
// ---------------------------------------------------------------------------

// احسب قيمة الشجرة بالتكرار الذاتي (recursion).
// env[i] فيها القيمة الحالية 0/1 للمتغير رقم i (P,Q,R,S).
bool eval(const NodeP &n, const bool env[4]) {
    if (n->op == "VAR") return env[n->var];
    if (n->op == "NOT") return !eval(n->a, env);
    return applyOp(n->op, eval(n->a, env), eval(n->b, env));
}

// امشي على الشجرة وعلّم المتغيرات اللي ظاهرة فيها،
// عشان الجدول يعرض أعمدة المتغيرات اللي المستخدم كتبها بس.
void collect(const NodeP &n, bool used[4]) {
    if (!n) return;
    if (n->op == "VAR") used[n->var] = true;
    collect(n->a, used);
    collect(n->b, used);
}

// الاختيار 2: اطبع جدول الصحة لتعبير كامل.
void exprTable(const string &text) {
    try {
        Parser p{tokenize(text)};
        NodeP tree = p.parse();

        bool used[4] = {false, false, false, false};
        collect(tree, used);
        vector<int> idx;                       // أرقام المتغيرات المستخدمة
        for (int i = 0; i < 4; i++) if (used[i]) idx.push_back(i);

        // صف العناوين: أسماء المتغيرات المستخدمة، وبعدها عمود النتيجة.
        cout << "\n";
        for (int i : idx) cout << VARS[i] << " ";
        cout << "| result\n------------------\n";

        // n متغيرات -> 2^n صف. العدّ التنازلي لـ k من 2^n-1 لحد 0
        // بيطبع الصف اللي كله 1 الأول والصف اللي كله 0 الآخر (زي الكتب).
        int n = idx.size();
        for (int k = (1 << n) - 1; k >= 0; k--) {
            bool env[4] = {false, false, false, false};
            for (int j = 0; j < n; j++) {
                // خد البت رقم (n-1-j) من k كقيمة للمتغير رقم j.
                env[idx[j]] = (k >> (n - 1 - j)) & 1;
                cout << tf(env[idx[j]]) << " ";
            }
            cout << "| " << tf(eval(tree, env)) << "\n";
        }
    } catch (const exception &e) {
        // أي خطأ من الـ tokenizer أو الـ parser بيتعرض للمستخدم بدل ما البرنامج يقع.
        cout << "Error: " << e.what() << "\n";
    }
}

// الاختيار 1: اطبع جدول الصحة لبوابة واحدة مدخلاتها A و B.
void opTable(const string &name) {
    // رموز شكلها حلو للعنوان؛ باقي البوابات بتتعرض باسمها.
    static const map<string, string> shown = {{"XOR", "⊕"}, {"IMPLIES", "→"}, {"IFF", "↔"}};
    string sym = shown.count(name) ? shown.at(name) : name;
    try {
        cout << "\nA B | A " << sym << " B\n------------\n";
        for (int a = 1; a >= 0; --a)
            for (int b = 1; b >= 0; --b)
                cout << tf(a) << " " << tf(b) << " | " << tf(applyOp(name, a, b)) << "\n";
    } catch (...) {
        // applyOp بترمي خطأ لو الاسم مش معروف.
        cout << "Unknown operation (AND OR XOR IMPLIES IFF NAND NOR)\n";
    }
}

// قائمة نصية بسيطة بتتكرر لحد ما المستخدم يختار 0 (أو الإدخال يخلص).
int main() {
    while (true) {
        cout << "\n=== Logic Gates Lab ===\n"
             << "1) Truth table for one operation\n"
             << "2) Truth table for an expression (P, Q, R, S together)\n"
             << "0) Exit\nChoose: ";
        string c;
        if (!getline(cin, c) || c == "0") break;   // وقف عند "0" أو لما الإدخال يخلص (Ctrl+D)
        if (c == "1") {
            cout << "Operation (AND OR XOR IMPLIES IFF NAND NOR): ";
            string n; getline(cin, n);
            for (auto &ch : n) ch = toupper(ch);   // اقبل الأسماء بحروف صغيرة كمان
            opTable(n);
        } else if (c == "2") {
            cout << "Expression, e.g. (P AND Q) -> (R OR S): ";
            string e; getline(cin, e);
            exprTable(e);
        }
    }
    return 0;
}
