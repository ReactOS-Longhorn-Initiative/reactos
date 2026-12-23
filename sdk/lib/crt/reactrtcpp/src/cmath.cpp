/*
 * PROJECT:     ReactOS C++ Standard Library
 * LICENSE:     MIT (https://spdx.org/licenses/MIT)
 * PURPOSE:     <cmath> functions msvcrt does not export, and the mathematical special functions
 * COPYRIGHT:   Copyright 2026 Justin Miller <justin.miller@reactos.org>
 */

/*
 * Every function here works in double; float results are rounded once by the header. The rational
 * approximations are Chebyshev expansions computed in high precision, and the algorithms are the
 * standard published ones: Carlson's duplication method for elliptic integrals, Temme's series and
 * Steed's continued fractions for Bessel functions, and Euler-Maclaurin summation for zeta.
 */

#include <cmath>
#include <climits>
#include <cfloat>
#include <cstdlib>
#include <limits>
#include <bit>
#include <float.h>

using std::_Rt_double_bits;

/* Coefficient tables, generated with 50 digit arithmetic */

static const double RtcppErfSmall[] =
{
    0.9754769393826541, -0.14226120510371365, 0.010035582187599796,
    -0.0005768764699767485, 2.741993125219606e-05, -1.1043175507344507e-06,
    3.8488755420345036e-08, -1.1808582533875466e-09, 3.2334215826050907e-11,
    -7.991015947004549e-13, 1.7990725113961456e-14, -3.718635487818693e-16,
    7.103599003714253e-18, -1.2612455119155226e-19,
};

static const double RtcppErfcx0[] =
{
    0.447795810680899, -0.14437117094579746, 0.02052348013327858,
    -0.0026459068473904633, 0.0003148828357127584, -3.501741816305982e-05,
    3.6716735606971222e-06, -3.654722598254305e-07, 3.4721186358948525e-08,
    -3.162115483017617e-09, 2.7705635476511733e-10, -2.3425031428441204e-11,
    1.916171382436389e-12, -1.5198378406714607e-13, 1.1711473727725093e-14,
    -8.78250623357929e-16, 6.41911560261423e-17, -4.578977398787957e-18,
    3.191725423126078e-19,
};

static const double RtcppErfcx1[] =
{
    0.24053480758125906, -0.07002344166079719, 0.009600878679433074,
    -0.0012498980008193367, 0.00015543814890469813, -1.855313555400582e-05,
    2.133592307604103e-06, -2.371402766692384e-07, 2.55413451244302e-08,
    -2.6717820267380714e-09, 2.7196732086441914e-10, -2.69849922254067e-11,
    2.6137310637536914e-12, -2.4745867372775445e-13, 2.292750085463851e-14,
    -2.0810401517313836e-15, 1.8521975554736953e-16, -1.617904086716717e-17,
    1.3880960917453333e-18, -1.170581377561085e-19,
};

static const double RtcppErfcx2[] =
{
    0.12902689965474168, -0.0420426781395118, 0.006698487121092753,
    -0.0010450916791743758, 0.00015985899884949414, -2.3998261587238652e-05,
    3.53906410506357e-06, -5.131303200649095e-07, 7.320268611264974e-08,
    -1.0282193129248155e-08, 1.4229088707596404e-09, -1.9411157958365732e-10,
    2.611796346594898e-11, -3.4677962235781513e-12, 4.5456029570973385e-13,
    -5.884864531875017e-14, 7.527649782554211e-15, -9.51743765070785e-16,
    1.189783691087327e-16, -1.4711054785450403e-17, 1.7996151024795913e-18,
    -2.178713234372413e-19, 2.6110959238780518e-20,
};

static const double RtcppErfcx3[] =
{
    0.06595751740567128, -0.022317105822831296, 0.0037510216489236186,
    -0.000626448062474568, 0.00010396751634725916, -1.7148985723428005e-05,
    2.8116183303261425e-06, -4.58245791383264e-07, 7.425231455584436e-08,
    -1.196284221002672e-08, 1.9165205207734976e-09, -3.053427527853596e-10,
    4.838332178843126e-11, -7.62562041877623e-12, 1.1955351381807862e-12,
    -1.864627851698216e-13, 2.893333467481443e-14, -4.466980507660146e-15,
    6.862313640329491e-16, -1.049056095277283e-16, 1.595982988812261e-17,
    -2.4165070074458207e-18, 3.64171630709184e-19, -5.462728183392179e-20,
    8.156895428539846e-21,
};

static const double RtcppErfcx4[] =
{
    0.030998143868543524, -0.01263150098846033, 0.0025697808301592667,
    -0.0005220260435322588, 0.00010588788964908579, -2.144675037712091e-05,
    4.337513042775245e-06, -8.759658235715624e-07, 1.766458951861482e-07,
    -3.5570737816618125e-08, 7.152502509509951e-09, -1.436156743924504e-09,
    2.8795668760858807e-10, -5.765497631187943e-11, 1.1527456639678317e-11,
    -2.3015478459796122e-12, 4.588799077002692e-13, -9.13636174999393e-14,
    1.8165418204875843e-14, -3.606766407912647e-15, 7.151443966739408e-16,
    -1.416038801850768e-16, 2.8000437257777024e-17, -5.5292375643203625e-18,
    1.090382744762845e-18, -2.147377791629328e-19, 4.2233412117336554e-20,
    -8.295155758399015e-21,
};

static const double RtcppLgammaLow[] =
{
    0.5992017652562684, -0.13523864407505012, 0.022912123058847742,
    -0.0045425014892086875, 0.0009737657453887527, -0.0002183918976031625,
    5.042759968846042e-05, -1.188348476697295e-05, 2.843082441768888e-06,
    -6.882434580587778e-07, 1.681901981132224e-07, -4.142337251877978e-08,
    1.0269232482208628e-08, -2.5601340515332235e-09, 6.413436775129348e-10,
    -1.6134553928150004e-10, 4.074210753908471e-11, -1.0322133272009862e-11,
    2.6229060193036037e-12, -6.682732659532457e-13, 1.7067615710175653e-13,
    -4.368612159379254e-14, 1.1204253833781605e-14, -2.8788468114442426e-15,
    7.40945781329903e-16, -1.9099853682358576e-16, 4.930593074707631e-17,
    -1.2745267653723452e-17, 3.2986728995664887e-18, -8.547397118448763e-19,
    2.2171761590642894e-19,
};

static const double RtcppLgammaHigh[] =
{
    0.40708363489205956, -0.06727175204439809, 0.007627939369125424,
    -0.000985676158621646, 0.00013667476108127202, -1.9791931854188872e-05,
    2.95029866655462e-06, -4.4888253938032005e-07, 6.933652838857692e-08,
    -1.0834539671028884e-08, 1.7084869905069902e-09, -2.7139678244550886e-10,
    4.3374125408079905e-11, -6.967374928802958e-12, 1.1240777117826463e-12,
    -1.820362991303608e-13, 2.957677869953836e-14, -4.819585241589139e-15,
    7.874046155877505e-16, -1.2894414389126011e-16, 2.1160408514301974e-17,
    -3.479225253493602e-18, 5.730673760952479e-19, -9.454340124103471e-20,
};

static const double RtcppRgammaTaylor[] =
{
    1.0, 0.5772156649015329, -0.6558780715202539,
    -0.04200263503409524, 0.16653861138229148, -0.04219773455554433,
    -0.009621971527876973, 0.0072189432466631, -0.0011651675918590652,
    -0.00021524167411495098, 0.0001280502823881162, -2.013485478078824e-05,
    -1.2504934821426706e-06, 1.133027231981696e-06, -2.056338416977607e-07,
    6.116095104481416e-09, 5.002007644469223e-09, -1.18127457048702e-09,
    1.0434267116911005e-10, 7.782263439905071e-12, -3.696805618642206e-12,
    5.100370287454476e-13, -2.0583260535665066e-14, -5.348122539423018e-15,
};

static const double RtcppE1Fit0[] =
{
    0.6660290478589338, 0.06242528843863769, -0.006439971522584476,
    0.0007188104965299417, -8.537148991010124e-05, 1.0648380975570468e-05,
    -1.380913541754629e-06, 1.8477934175040391e-07, -2.5364639654694244e-08,
    3.5560115645720356e-09, -5.0741153091793e-10, 7.349275201415891e-11,
    -1.0781522028549246e-11, 1.5992380278382651e-12, -2.3951290312260763e-13,
    3.617601958368821e-14, -5.505119418389822e-15, 8.433583113064263e-16,
    -1.2997392722785468e-16, 2.013919640074173e-17, -3.135802193119661e-18,
    4.904380759562693e-19, -7.701611926097918e-20,
};

static const double RtcppEiFit0[] =
{
    1.0617541261122074, 0.3204818671575579, -0.042933223592336596,
    0.0014638418337577367, 0.0002431410751831034, -4.978168268757248e-05,
    6.035009473338678e-06, -6.505270416492017e-07, 7.171713439925797e-08,
    -8.465345854988548e-09, 1.0662694505467125e-09, -1.409376311820014e-10,
    1.927953126007764e-11, -2.7051261114251903e-12, 3.871135057490832e-13,
    -5.628563232818637e-14, 8.292499774502332e-15, -1.2354301063161407e-15,
    1.858277935583158e-16, -2.818503893576128e-17, 4.306268318568946e-18,
    -6.622088595386533e-19,
};

static const double RtcppE1Fit1[] =
{
    0.7802359009758556, 0.05057911157732128, -0.006113806466446871,
    0.000769865860518743, -0.00010029543689856821, 1.3441723236134673e-05,
    -1.8447925285347979e-06, 2.5831692135853973e-07, -3.679358621999199e-08,
    5.318025436335567e-09, -7.784409115294726e-10, 1.1520951705972108e-10,
    -1.7216711602569638e-11, 2.594894088284198e-12, -3.9407859720281027e-13,
    6.025442780159297e-14, -9.269118073601307e-15, 1.4337509977215813e-15,
    -2.2288061071107086e-16, 3.4804904108859153e-17, -5.457689778635536e-18,
    8.590701861839218e-19, -1.3569641351292403e-19,
};

static const double RtcppEiFit1[] =
{
    1.4376586290511293, 0.03909377122824879, -0.04707737189187475,
    0.00948805837626918, -0.001000923180704082, 4.120491612497998e-05,
    6.128693771002947e-06, -1.6952745129803853e-06, 2.588514280461473e-07,
    -3.2825492771468743e-08, 3.932730985591191e-09, -4.75475606604279e-10,
    5.974442590083626e-11, -7.840671028269198e-12, 1.0677809784338984e-12,
    -1.4961830844532642e-13, 2.1423410076749846e-14, -3.119756394208668e-15,
    4.605342025108993e-16, -6.875562055134835e-17, 1.0363740428888087e-17,
    -1.5751240401486292e-18, 2.4112876176131847e-19,
};

static const double RtcppE1Fit2[] =
{
    0.8668048373433986, 0.03572951235592642, -0.004895924553521569,
    0.0006834820096427278, -9.697663181268821e-05, 1.3956364689041613e-05,
    -2.0337277146399377e-06, 2.9963382373397474e-07, -4.4578239842876726e-08,
    6.689975217887511e-09, -1.0118056680552709e-09, 1.540981678654776e-10,
    -2.3617216914095798e-11, 3.640264299621689e-12, -5.640076947174522e-13,
    8.77986545313411e-14, -1.372675524945663e-14, 2.1546255606572506e-15,
    -3.394404761184661e-16, 5.3656492372874137e-17, -8.508236929528642e-18,
    1.3530645499989644e-18, -2.157604494896264e-19,
};

static const double RtcppEiFit2[] =
{
    1.295469556667719, -0.12953671050220272, 0.015619178993026518,
    0.001081056182690445, -0.0010131141268412127, 0.00026966786425212204,
    -4.711058963902617e-05, 5.954379044165381e-06, -5.07953236603907e-07,
    1.1438367968421183e-08, 5.957005844551373e-09, -1.556132167909376e-09,
    2.674726196156546e-10, -3.895910801746529e-11, 5.246906188762711e-12,
    -6.859041066759816e-13, 8.975409058736508e-14, -1.1965035351110518e-14,
    1.6363274167997702e-15, -2.295537361907299e-16, 3.292157063863795e-17,
    -4.807130879442303e-18, 7.121307877303298e-19,
};

static const double RtcppE1Fit3[] =
{
    0.9246258127074481, 0.02242604690482162, -0.0033632854246972467,
    0.000508112072411939, -7.727718728604625e-05, 1.1824509210703232e-05,
    -1.8193981013257861e-06, 2.8137342677733915e-07, -4.3718887142567354e-08,
    6.822208735815324e-09, -1.0688256661208497e-09, 1.6806821429675563e-10,
    -2.6518258872278925e-11, 4.197400744600689e-12, -6.663421018619054e-13,
    1.0607419632501671e-13, -1.692934262913149e-14, 2.7084290282962213e-15,
    -4.342874130539665e-16, 6.978472794313339e-17, -1.1236027899874593e-17,
    1.8125285204648805e-18, -2.9290773879403543e-19,
};

static const double RtcppEiFit3[] =
{
    1.1144740847193884, -0.05192969196396013, 0.01204901972001835,
    -0.002724424682650376, 0.000561834705727686, -9.730739774113749e-05,
    1.1985603421364367e-05, -2.393643632037028e-07, -4.048858904478838e-07,
    1.5090854885368983e-07, -3.6845767071859496e-08, 7.1733801269563855e-09,
    -1.1734140667702304e-09, 1.628317553407634e-10, -1.8660323726782263e-11,
    1.5663317983352395e-12, -3.393560925431082e-14, -2.2199342064911206e-14,
    6.4823811741975605e-15, -1.2770377987365327e-15, 2.140340486544039e-16,
    -3.2816348084131046e-17, 4.775371993148473e-18, -6.754279312116656e-19,
};

static const double RtcppE1Fit4[] =
{
    0.9594354643424124, 0.012870093055632838, -0.0020471380915025174,
    0.00032643986998048114, -5.217779673400878e-05, 8.358640902761557e-06,
    -1.3418329765298758e-06, 2.1583592432992e-07, -3.4782826071477125e-08,
    5.615373870172731e-09, -9.080820839784178e-10, 1.4708451362150054e-10,
    -2.3859953703443057e-11, 3.876152255753677e-12, -6.305660708507807e-13,
    1.0271428890900511e-13, -1.6752337405683396e-14, 2.73551886967006e-15,
    -4.471989734020815e-16, 7.318753370332178e-17, -1.1990255223614745e-17,
    1.966326937412228e-18, -3.2277591889708736e-19,
};

static const double RtcppEiFit4[] =
{
    1.049135077074725, -0.018738391008657387, 0.003601178189587646,
    -0.0006987766576406, 0.00013722595447169367, -2.734556685784662e-05,
    5.540692614217974e-06, -1.1411600009436787e-06, 2.3785999850381753e-07,
    -4.970040906425455e-08, 1.0264020911084718e-08, -2.058602867554637e-09,
    3.9284825871578467e-10, -6.95165739255429e-11, 1.0956628568285235e-11,
    -1.406209618249368e-12, 1.0071255638729923e-13, 1.6276946806977994e-14,
    -9.676871999046342e-15, 2.8960401035461566e-15, -6.895596207182392e-16,
    1.4332148335712534e-16, -2.6900275037437816e-17, 4.6259753338926556e-18,
    -7.323800253084149e-19, 1.0644319891942358e-19,
};

static const double RtcppE1Fit5[] =
{
    0.978868882322758, 0.0069566873059839366, -0.001146032905484081,
    0.00018894005274336037, -3.11725031859612e-05, 5.146701199393139e-06,
    -8.503257477789458e-07, 1.4058234058457857e-07, -2.3257108385731342e-08,
    3.849914260603814e-09, -6.376877848978893e-10, 1.056862622516316e-10,
    -1.7525662865338267e-11, 2.9078249988477997e-12, -4.827171556652063e-13,
    8.017536153956512e-14, -1.332312835502427e-14, 2.2150433769867805e-15,
    -3.6843672190420316e-16, 6.131156445625211e-17, -1.0207399248547973e-17,
    1.7001046251269336e-18, -2.8328193489884506e-19,
};

static const double RtcppEiFit5[] =
{
    1.0232190239053947, -0.008357023270078935, 0.001505857704895349,
    -0.00027170942428822925, 4.909658124382302e-05, -8.885156428985922e-06,
    1.6106180775614807e-06, -2.924731150572782e-07, 5.3211379727585146e-08,
    -9.700995363800463e-09, 1.772557268415755e-09, -3.246755022063428e-10,
    5.963145402861342e-11, -1.0985330915720424e-11, 2.0306200691021284e-12,
    -3.7681295863921964e-13, 7.023472083947541e-14, -1.3158216760883086e-14,
    2.4796025751926046e-15, -4.703550646832943e-16, 8.986424390242093e-17,
    -1.7297332350786665e-17, 3.3532802317974446e-18, -6.5400724977597975e-19,
    1.28064494720058e-19,
};

static const double RtcppEiRoot[] =
{
    3.9366948912039956, -0.6623597571239934, 0.1313348119341044,
    -0.026034443884707187, 0.005581887966789767, -0.0012452531028024772,
    0.000285803263001995, -6.696932872781748e-05, 1.5942700616680815e-05,
    -3.843024284617622e-06, 9.357799032066582e-07, -2.297727452839771e-07,
    5.6815440107716847e-08, -1.4132712436238421e-08, 3.5336034012512022e-09,
    -8.874716767825763e-10, 2.2376876809661473e-10, -5.661833736139058e-11,
    1.4370225719301373e-11, -3.657466125433888e-12, 9.332306591915926e-13,
    -2.3866453723981354e-13, 6.116300692166283e-14, -1.5704167091927892e-14,
    4.039230732076414e-15, -1.0405922118802155e-15, 2.684774792399063e-16,
    -6.936390329357007e-17, 1.7943844805044376e-17, -4.6474639561466306e-18,
    1.2050388515394298e-18,
};

static const double RtcppEiZeroHigh = 0.3725074107813666;
static const double RtcppEiZeroLow = 1.3140183414386028e-17;

static const double RtcppZetaCenter[] =
{
    0.5351539258960496, 0.11461224346200952, -0.004422279122379583,
    -0.00047646327536658494, 6.900464159318971e-05, -2.116829250453513e-06,
    -2.8310545922301005e-07, 3.6785645771475496e-08, -1.5637267597549767e-09,
    -5.1547015307693185e-11, 1.135564325310767e-11, -7.127797013057024e-13,
    1.3843116071273548e-14, 1.4212316070820243e-15, -1.5497375110607612e-16,
    7.416821774427827e-18, -1.1090755651051485e-19,
};

static const double RtcppBernoulliRatio[] =
{
    0.08333333333333333, -0.001388888888888889, 3.306878306878307e-05,
    -8.267195767195768e-07, 2.08767569878681e-08, -5.284190138687493e-10,
    1.3382536530684679e-11, -3.3896802963225827e-13, 8.586062056277845e-15,
    -2.174868698558062e-16, 5.5090028283602295e-18, -1.3954464685812522e-19,
    3.534707039629467e-21, -8.953517427037546e-23, 2.267952452337683e-24,
};

static const double RtcppPi = 3.141592653589793;
static const double RtcppPiLow = 1.2246467991473532e-16;
static const double RtcppEuler = 0.5772156649015329;
static const double RtcppLn2 = 0.6931471805599453;
static const double RtcppHalfLog2Pi = 0.9189385332046728;
static const double RtcppSqrt2Pi = 2.5066282746310002;
static const double RtcppEpsilon = 2.220446049250313e-16;

static
double
RtcppFromBits(
    unsigned long long Bits)
{
    return __builtin_bit_cast(double, Bits);
}

static
double
RtcppInfinity()
{
    return std::numeric_limits<double>::infinity();
}

static
double
RtcppDomainError()
{
    errno = EDOM;
    return std::numeric_limits<double>::quiet_NaN();
}

static
double
RtcppRangeError(
    double Value)
{
    errno = ERANGE;
    return Value;
}

/* Reports overflow to infinity from finite arguments */
static
double
RtcppCheckOverflow(
    double Value)
{
    if (std::isinf(Value))
        errno = ERANGE;
    return Value;
}

static
bool
RtcppIsInteger(
    double Value)
{
    return std::isfinite(Value) && std::_Rt_trunc(Value) == Value;
}

/* Exponent of the leading bit of a finite nonzero value, subnormals included */
static
int
RtcppExponentOf(
    double Value)
{
    unsigned long long Bits = _Rt_double_bits(Value);
    int Field = static_cast<int>((Bits >> 52) & 0x7FF);
    unsigned long long Fraction = Bits & 0xFFFFFFFFFFFFFULL;

    if (Field != 0)
        return Field - 1023;
    return 63 - std::countl_zero(Fraction) - 1074;
}

/* Clenshaw sum of a Chebyshev series on [Low, High] */
static
double
RtcppChebyshev(
    const double *Coefficients,
    int Count,
    double Low,
    double High,
    double Value)
{
    double T = (2 * Value - (Low + High)) / (High - Low);
    double Next = 0;
    double AfterNext = 0;

    for (int Index = Count - 1; Index >= 1; Index--)
    {
        double Current = Coefficients[Index] + 2 * T * Next - AfterNext;

        AfterNext = Next;
        Next = Current;
    }
    return Coefficients[0] + T * Next - AfterNext;
}

#define RTCPP_CHEBYSHEV(Table, Low, High, Value) \
    RtcppChebyshev(Table, static_cast<int>(sizeof(Table) / sizeof(Table[0])), Low, High, Value)

/* Exact product as a sum of two doubles, by Dekker's splitting */
static
double
RtcppTwoProduct(
    double Left,
    double Right,
    double *Error)
{
    const double Splitter = 134217729.0;
    double Product = Left * Right;
    double Scaled = Splitter * Left;
    double LeftHigh = Scaled - (Scaled - Left);
    double LeftLow = Left - LeftHigh;

    Scaled = Splitter * Right;
    double RightHigh = Scaled - (Scaled - Right);
    double RightLow = Right - RightHigh;

    *Error = ((LeftHigh * RightHigh - Product) + LeftHigh * RightLow + LeftLow * RightHigh) + LeftLow * RightLow;
    return Product;
}

/* sin(pi x) and cos(pi x) with exact argument reduction */
static
double
RtcppSinPi(
    double Value)
{
    double Reduced = Value - 2 * std::_Rt_round(Value * 0.5);
    double Magnitude = std::fabs(Reduced);
    double Result;

    if (Magnitude <= 0.25)
        Result = std::sin(RtcppPi * Magnitude);
    else if (Magnitude <= 0.75)
        Result = std::cos(RtcppPi * (Magnitude - 0.5));
    else
        Result = std::sin(RtcppPi * (1 - Magnitude));
    return Reduced < 0 ? -Result : Result;
}

static
double
RtcppCosPi(
    double Value)
{
    double Magnitude = std::fabs(Value - 2 * std::_Rt_round(Value * 0.5));

    if (Magnitude <= 0.25)
        return std::cos(RtcppPi * Magnitude);
    if (Magnitude <= 0.75)
        return std::sin(RtcppPi * (0.5 - Magnitude));
    return -std::cos(RtcppPi * (1 - Magnitude));
}

/* Rounding */

double
std::_Rt_trunc(
    double Value) noexcept
{
    unsigned long long Bits = _Rt_double_bits(Value);
    int Exponent = static_cast<int>((Bits >> 52) & 0x7FF) - 1023;

    if (Exponent >= 52)
        return Value;
    if (Exponent < 0)
        return RtcppFromBits(Bits & (1ULL << 63));
    return RtcppFromBits(Bits & ~((1ULL << (52 - Exponent)) - 1));
}

double
std::_Rt_round(
    double Value) noexcept
{
    unsigned long long Bits = _Rt_double_bits(Value);
    int Exponent = static_cast<int>((Bits >> 52) & 0x7FF) - 1023;

    if (Exponent >= 52)
        return Value;
    if (Exponent < -1)
        return RtcppFromBits(Bits & (1ULL << 63));
    if (Exponent == -1)
        return _Rt_copysign(1.0, Value);

    /* Adding half a unit carries into the integer part when the fraction is at least one half */
    Bits += 1ULL << (51 - Exponent);
    return RtcppFromBits(Bits & ~((1ULL << (52 - Exponent)) - 1));
}

double
std::_Rt_nearbyint(
    double Value) noexcept
{
    if (!(std::fabs(Value) < 4503599627370496.0))
        return Value;

    double Whole = _Rt_trunc(Value);
    double Fraction = Value - Whole;
    double Result = Whole;

    switch (_controlfp(0, 0) & _MCW_RC)
    {
        case _RC_CHOP:
            break;

        case _RC_DOWN:
            if (Fraction < 0)
                Result = Whole - 1;
            break;

        case _RC_UP:
            if (Fraction > 0)
                Result = Whole + 1;
            break;

        default:
        {
            double Distance = std::fabs(Fraction);
            bool Odd = (static_cast<long long>(Whole) & 1) != 0;

            if (Distance > 0.5 || (Distance == 0.5 && Odd))
                Result = Whole + (Value < 0 ? -1 : 1);
            break;
        }
    }
    return _Rt_copysign(Result, Value);
}

double
std::_Rt_rint(
    double Value) noexcept
{
    return _Rt_nearbyint(Value);
}

long
std::_Rt_lrint(
    double Value) noexcept
{
    double Result = _Rt_nearbyint(Value);

    if (!(Result >= -2147483648.0 && Result < 2147483648.0))
    {
        errno = EDOM;
        return LONG_MIN;
    }
    return static_cast<long>(Result);
}

long long
std::_Rt_llrint(
    double Value) noexcept
{
    double Result = _Rt_nearbyint(Value);

    if (!(Result >= -9223372036854775808.0 && Result < 9223372036854775808.0))
    {
        errno = EDOM;
        return LLONG_MIN;
    }
    return static_cast<long long>(Result);
}

long
std::_Rt_lround(
    double Value) noexcept
{
    double Result = _Rt_round(Value);

    if (!(Result >= -2147483648.0 && Result < 2147483648.0))
    {
        errno = EDOM;
        return LONG_MIN;
    }
    return static_cast<long>(Result);
}

long long
std::_Rt_llround(
    double Value) noexcept
{
    double Result = _Rt_round(Value);

    if (!(Result >= -9223372036854775808.0 && Result < 9223372036854775808.0))
    {
        errno = EDOM;
        return LLONG_MIN;
    }
    return static_cast<long long>(Result);
}

/* Exponent manipulation */

int
std::_Rt_ilogb(
    double Value) noexcept
{
    if (Value == 0)
    {
        errno = EDOM;
        return FP_ILOGB0;
    }
    if (std::isnan(Value))
    {
        errno = EDOM;
        return FP_ILOGBNAN;
    }
    if (std::isinf(Value))
    {
        errno = EDOM;
        return INT_MAX;
    }
    return RtcppExponentOf(Value);
}

double
std::_Rt_logb(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (std::isinf(Value))
        return RtcppInfinity();
    if (Value == 0)
        return RtcppRangeError(-RtcppInfinity());
    return RtcppExponentOf(Value);
}

/* Steps through powers of two so that only the last multiplication can round */
double
std::_Rt_scalbln(
    double Value,
    long Exponent) noexcept
{
    double Result = Value;

    if (Value == 0 || !std::isfinite(Value))
        return Value;

    if (Exponent > 3000)
        Exponent = 3000;
    else if (Exponent < -3000)
        Exponent = -3000;

    for (int Step = 0; Step < 2 && Exponent > 1023; Step++)
    {
        Result *= RtcppFromBits(0x7FEULL << 52);
        Exponent -= 1023;
    }
    for (int Step = 0; Step < 2 && Exponent < -1022; Step++)
    {
        /* 2^-969 keeps the value normal, leaving room for the final rounding */
        Result *= RtcppFromBits(0x036ULL << 52);
        Exponent += 969;
    }
    if (Exponent > 1023)
        Exponent = 1023;
    else if (Exponent < -1022)
        Exponent = -1022;

    Result *= RtcppFromBits(static_cast<unsigned long long>(Exponent + 1023) << 52);
    if (std::isinf(Result) || Result == 0)
        errno = ERANGE;
    return Result;
}

double
std::_Rt_nextafter(
    double Left,
    double Right) noexcept
{
    if (std::isnan(Left) || std::isnan(Right))
        return Left + Right;
    if (Left == Right)
        return Right;
    if (Left == 0)
    {
        errno = ERANGE;
        return _Rt_copysign(RtcppFromBits(1), Right);
    }

    unsigned long long Bits = _Rt_double_bits(Left);

    if ((Left < Right) == (Left > 0))
        Bits++;
    else
        Bits--;

    double Result = RtcppFromBits(Bits);
    int Class = _Rt_classify(Result);

    if (Class == FP_INFINITE || Class == FP_SUBNORMAL || Class == FP_ZERO)
        errno = ERANGE;
    return Result;
}

float
std::_Rt_nextafterf(
    float Left,
    float Right) noexcept
{
    return _Rt_nexttowardf(Left, Right);
}

float
std::_Rt_nexttowardf(
    float Left,
    double Right) noexcept
{
    if (std::isnan(Left) || std::isnan(Right))
        return static_cast<float>(Left + Right);
    if (Left == Right)
        return static_cast<float>(Right);
    if (Left == 0)
    {
        errno = ERANGE;
        return Right < 0 ? -__builtin_bit_cast(float, 1U) : __builtin_bit_cast(float, 1U);
    }

    unsigned int Bits = _Rt_float_bits(Left);

    if ((Left < Right) == (Left > 0))
        Bits++;
    else
        Bits--;

    float Result = __builtin_bit_cast(float, Bits);
    int Class = _Rt_classify(Result);

    if (Class == FP_INFINITE || Class == FP_SUBNORMAL || Class == FP_ZERO)
        errno = ERANGE;
    return Result;
}

/* Remainders */

double
std::_Rt_remquo(
    double Left,
    double Right,
    int *Quotient) noexcept
{
    const double Huge = DBL_MAX;
    double Remainder = std::fabs(Left);
    double Divisor = std::fabs(Right);
    int Bits = 0;
    bool Up;

    *Quotient = 0;
    if (std::isnan(Left) || std::isnan(Right))
        return Left + Right;
    if (std::isinf(Left) || Right == 0)
        return RtcppDomainError();
    if (std::isinf(Right))
        return Left;

    /* Reduce below eight divisors, then peel off the last three quotient bits exactly */
    if (Divisor <= Huge / 8)
        Remainder = std::fmod(Remainder, 8 * Divisor);
    if (Divisor <= Huge / 4 && Remainder >= 4 * Divisor)
    {
        Remainder -= 4 * Divisor;
        Bits += 4;
    }
    if (Divisor <= Huge / 2 && Remainder >= 2 * Divisor)
    {
        Remainder -= 2 * Divisor;
        Bits += 2;
    }
    if (Remainder >= Divisor)
    {
        Remainder -= Divisor;
        Bits += 1;
    }

    /* Round the quotient to nearest, ties to even */
    if (Divisor < 2 * DBL_MIN)
        Up = 2 * Remainder > Divisor || (2 * Remainder == Divisor && (Bits & 1));
    else
        Up = Remainder > 0.5 * Divisor || (Remainder == 0.5 * Divisor && (Bits & 1));
    if (Up)
    {
        Remainder -= Divisor;
        Bits += 1;
    }

    Bits &= 7;
    *Quotient = std::signbit(Left) != std::signbit(Right) ? -Bits : Bits;
    if (Remainder == 0)
        return _Rt_copysign(0.0, Left);
    return std::signbit(Left) ? -Remainder : Remainder;
}

double
std::_Rt_remainder(
    double Left,
    double Right) noexcept
{
    int Quotient;

    return _Rt_remquo(Left, Right, &Quotient);
}

double
std::_Rt_fdim(
    double Left,
    double Right) noexcept
{
    if (std::isnan(Left) || std::isnan(Right))
        return Left + Right;
    if (Left <= Right)
        return 0.0;
    return RtcppCheckOverflow(Left - Right);
}

float
std::_Rt_fdimf(
    float Left,
    float Right) noexcept
{
    if (std::isnan(Left) || std::isnan(Right))
        return Left + Right;
    if (Left <= Right)
        return 0.0F;

    float Result = Left - Right;

    if (std::isinf(Result))
        errno = ERANGE;
    return Result;
}

/* Fused multiply add, done exactly in 128 bit integers */

struct RTCPP_UINT128
{
    unsigned long long High;
    unsigned long long Low;
};

static
RTCPP_UINT128
RtcppMultiply64(
    unsigned long long Left,
    unsigned long long Right)
{
    unsigned long long LeftLow = Left & 0xFFFFFFFF, LeftHigh = Left >> 32;
    unsigned long long RightLow = Right & 0xFFFFFFFF, RightHigh = Right >> 32;
    unsigned long long LowLow = LeftLow * RightLow;
    unsigned long long LowHigh = LeftLow * RightHigh;
    unsigned long long HighLow = LeftHigh * RightLow;
    unsigned long long Middle = (LowLow >> 32) + (LowHigh & 0xFFFFFFFF) + (HighLow & 0xFFFFFFFF);
    RTCPP_UINT128 Result;

    Result.Low = (LowLow & 0xFFFFFFFF) | (Middle << 32);
    Result.High = LeftHigh * RightHigh + (LowHigh >> 32) + (HighLow >> 32) + (Middle >> 32);
    return Result;
}

static
int
RtcppBitLength128(
    RTCPP_UINT128 Value)
{
    if (Value.High)
        return 128 - std::countl_zero(Value.High);
    return 64 - std::countl_zero(Value.Low);
}

static
RTCPP_UINT128
RtcppShiftLeft128(
    RTCPP_UINT128 Value,
    int Shift)
{
    RTCPP_UINT128 Result;

    if (Shift == 0)
        return Value;
    if (Shift >= 64)
    {
        Result.High = Value.Low << (Shift - 64);
        Result.Low = 0;
        return Result;
    }
    Result.High = (Value.High << Shift) | (Value.Low >> (64 - Shift));
    Result.Low = Value.Low << Shift;
    return Result;
}

/* Shifts right and reports whether any nonzero bit fell off */
static
RTCPP_UINT128
RtcppShiftRight128(
    RTCPP_UINT128 Value,
    int Shift,
    bool *Lost)
{
    RTCPP_UINT128 Result;

    *Lost = false;
    if (Shift == 0)
        return Value;
    if (Shift >= 128)
    {
        *Lost = Value.High != 0 || Value.Low != 0;
        Result.High = Result.Low = 0;
        return Result;
    }
    if (Shift >= 64)
    {
        *Lost = Value.Low != 0 || (Shift > 64 && (Value.High << (128 - Shift)) != 0);
        Result.Low = Shift == 64 ? Value.High : Value.High >> (Shift - 64);
        Result.High = 0;
        return Result;
    }
    *Lost = (Value.Low << (64 - Shift)) != 0;
    Result.Low = (Value.Low >> Shift) | (Value.High << (64 - Shift));
    Result.High = Value.High >> Shift;
    return Result;
}

static
bool
RtcppLess128(
    RTCPP_UINT128 Left,
    RTCPP_UINT128 Right)
{
    return Left.High < Right.High || (Left.High == Right.High && Left.Low < Right.Low);
}

static
RTCPP_UINT128
RtcppAdd128(
    RTCPP_UINT128 Left,
    RTCPP_UINT128 Right)
{
    RTCPP_UINT128 Result;

    Result.Low = Left.Low + Right.Low;
    Result.High = Left.High + Right.High + (Result.Low < Left.Low ? 1 : 0);
    return Result;
}

static
RTCPP_UINT128
RtcppSubtract128(
    RTCPP_UINT128 Left,
    RTCPP_UINT128 Right)
{
    RTCPP_UINT128 Result;

    Result.Low = Left.Low - Right.Low;
    Result.High = Left.High - Right.High - (Left.Low < Right.Low ? 1 : 0);
    return Result;
}

/* Rounds Value * 2^Exponent to the nearest double, ties to even */
static
double
RtcppRound128(
    bool Negative,
    RTCPP_UINT128 Value,
    int Exponent)
{
    int Length = RtcppBitLength128(Value);
    int Top = Exponent + Length - 1;
    int Keep = Top >= -1022 ? 53 : 53 - (-1022 - Top);
    int Drop = Length - Keep;
    unsigned long long Mantissa;
    unsigned long long Bits;

    if (Top > 1023)
        return RtcppRangeError(Negative ? -RtcppInfinity() : RtcppInfinity());

    if (Drop <= 0)
    {
        Mantissa = Value.Low << -Drop;
    }
    else if (Drop > Length)
    {
        Mantissa = 0;
    }
    else
    {
        bool Lost;
        RTCPP_UINT128 Kept = RtcppShiftRight128(Value, Drop, &Lost);
        RTCPP_UINT128 Rest = RtcppSubtract128(Value, RtcppShiftLeft128(Kept, Drop));
        RTCPP_UINT128 Half = RtcppShiftLeft128({0, 1}, Drop - 1);

        Mantissa = Kept.Low;
        if (RtcppLess128(Half, Rest) || (!RtcppLess128(Rest, Half) && (Mantissa & 1)))
            Mantissa++;
    }

    if (Top >= -1022)
    {
        if (Mantissa >> 53)
        {
            Mantissa >>= 1;
            Top++;
            if (Top > 1023)
                return RtcppRangeError(Negative ? -RtcppInfinity() : RtcppInfinity());
        }
        Bits = (static_cast<unsigned long long>(Top + 1023) << 52) | (Mantissa & 0xFFFFFFFFFFFFFULL);
    }
    else
    {
        /* A subnormal that rounds up to 2^52 becomes the smallest normal by itself */
        Bits = Mantissa;
    }
    if (Negative)
        Bits |= 1ULL << 63;
    return RtcppFromBits(Bits);
}

static
void
RtcppDecompose(
    double Value,
    unsigned long long *Mantissa,
    int *Exponent,
    bool *Negative)
{
    unsigned long long Bits = _Rt_double_bits(Value);
    int Field = static_cast<int>((Bits >> 52) & 0x7FF);

    *Negative = (Bits >> 63) != 0;
    *Mantissa = Bits & 0xFFFFFFFFFFFFFULL;
    if (Field == 0)
    {
        *Exponent = -1074;
    }
    else
    {
        *Mantissa |= 1ULL << 52;
        *Exponent = Field - 1075;
    }
}

double
std::_Rt_fma(
    double X,
    double Y,
    double Z) noexcept
{
    if (!std::isfinite(X) || !std::isfinite(Y))
        return X * Y + Z;
    if (!std::isfinite(Z))
        return Z;
    if (X == 0 || Y == 0)
        return X * Y + Z;
    if (Z == 0)
        return X * Y;

    unsigned long long MantissaX, MantissaY, MantissaZ;
    int ExponentX, ExponentY, ExponentZ;
    bool NegativeX, NegativeY, NegativeZ;

    RtcppDecompose(X, &MantissaX, &ExponentX, &NegativeX);
    RtcppDecompose(Y, &MantissaY, &ExponentY, &NegativeY);
    RtcppDecompose(Z, &MantissaZ, &ExponentZ, &NegativeZ);

    /* Both terms get their leading bit at bit 125, leaving room for a carry and a sticky bit */
    RTCPP_UINT128 Product = RtcppMultiply64(MantissaX, MantissaY);
    int ShiftProduct = 126 - RtcppBitLength128(Product);
    int ExponentProduct = ExponentX + ExponentY - ShiftProduct;
    RTCPP_UINT128 Addend = {0, MantissaZ};
    int ShiftAddend = 126 - RtcppBitLength128(Addend);
    int ExponentAddend = ExponentZ - ShiftAddend;
    bool NegativeProduct = NegativeX != NegativeY;

    Product = RtcppShiftLeft128(Product, ShiftProduct);
    Addend = RtcppShiftLeft128(Addend, ShiftAddend);

    RTCPP_UINT128 Large = Product, Small = Addend;
    int ExponentLarge = ExponentProduct, ExponentSmall = ExponentAddend;
    bool NegativeLarge = NegativeProduct, NegativeSmall = NegativeZ;

    if (ExponentAddend > ExponentProduct)
    {
        Large = Addend;
        Small = Product;
        ExponentLarge = ExponentAddend;
        ExponentSmall = ExponentProduct;
        NegativeLarge = NegativeZ;
        NegativeSmall = NegativeProduct;
    }

    bool Lost;
    int Shift = ExponentLarge - ExponentSmall;

    Small = RtcppShiftRight128(Small, Shift > 200 ? 200 : Shift, &Lost);

    RTCPP_UINT128 Sum;
    bool Negative;
    int Sticky = 0;

    if (NegativeLarge == NegativeSmall)
    {
        Sum = RtcppAdd128(Large, Small);
        Negative = NegativeLarge;
        Sticky = Lost ? 1 : 0;
    }
    else if (!RtcppLess128(Large, Small))
    {
        Sum = RtcppSubtract128(Large, Small);
        Negative = NegativeLarge;
        Sticky = Lost ? -1 : 0;
    }
    else
    {
        /* Only possible without a shift, so nothing was lost */
        Sum = RtcppSubtract128(Small, Large);
        Negative = NegativeSmall;
    }

    if (Sum.High == 0 && Sum.Low == 0)
        return 0.0;

    /* One more bit, odd when bits were lost, keeps the value on the correct side of any tie */
    Sum = RtcppShiftLeft128(Sum, 1);
    if (Sticky > 0)
        Sum = RtcppAdd128(Sum, {0, 1});
    else if (Sticky < 0)
        Sum = RtcppSubtract128(Sum, {0, 1});
    return RtcppRound128(Negative, Sum, ExponentLarge - 1);
}

/* The float product is exact in double; rounding the sum to odd makes the final rounding correct */
float
std::_Rt_fmaf(
    float X,
    float Y,
    float Z) noexcept
{
    double Product = static_cast<double>(X) * Y;
    double Addend = Z;
    double Sum = Product + Addend;

    if (std::isfinite(Sum))
    {
        double Virtual = Sum - Product;
        double Error = (Product - (Sum - Virtual)) + (Addend - Virtual);

        if (Error != 0 && (_Rt_double_bits(Sum) & 1) == 0)
        {
            unsigned long long Bits = _Rt_double_bits(Sum);

            if ((Error > 0) == (Sum > 0))
                Bits++;
            else
                Bits--;
            Sum = RtcppFromBits(Bits);
        }
    }
    return _Rt_narrow(Sum);
}

/* Roots, logarithms and exponentials */

double
std::_Rt_cbrt(
    double Value) noexcept
{
    if (Value == 0 || !std::isfinite(Value))
        return Value;

    /* Scale by a power of eight into [1, 8) so the root lands in [1, 2) */
    double Magnitude = std::fabs(Value);
    int Exponent = RtcppExponentOf(Magnitude);
    int Third = (Exponent >= 0 ? Exponent : Exponent - 2) / 3;
    double Scaled = _Rt_scalbln(Magnitude, -3L * Third);
    double Root = std::pow(Scaled, 1.0 / 3.0);

    Root -= (Root - Scaled / (Root * Root)) / 3;

    /* Pick the neighbor whose cube is closest, from an exact residual */
    double Best = Root;
    double BestResidual = RtcppInfinity();

    for (int Step = -1; Step <= 1; Step++)
    {
        double Candidate = RtcppFromBits(_Rt_double_bits(Root) + Step);
        double SquareError, CubeError;
        double Square = RtcppTwoProduct(Candidate, Candidate, &SquareError);
        double Cube = RtcppTwoProduct(Square, Candidate, &CubeError);
        double Residual = std::fabs((Cube - Scaled) + CubeError + SquareError * Candidate);

        if (Residual < BestResidual)
        {
            BestResidual = Residual;
            Best = Candidate;
        }
    }

    Best = _Rt_scalbln(Best, Third);
    return Value < 0 ? -Best : Best;
}

double
std::_Rt_log2(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value < 0)
        return RtcppDomainError();
    if (Value == 0)
        return RtcppRangeError(-RtcppInfinity());
    if (std::isinf(Value))
        return Value;

    /* Split off the binary exponent, leaving a mantissa in [sqrt(1/2), sqrt(2)) */
    int Exponent = RtcppExponentOf(Value);
    double Mantissa = _Rt_scalbln(Value, -Exponent);

    if (Mantissa > 1.4142135623730951)
    {
        Mantissa *= 0.5;
        Exponent++;
    }
    if (Mantissa == 1)
        return Exponent;

    double Log = std::log(Mantissa);

    return Exponent + (Log * 1.4426950408889634 + Log * 2.0355273740931033e-17);
}

/* Kahan's method: the rounding error of 1 + x cancels between the logarithm and the division */
double
std::_Rt_log1p(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value < -1)
        return RtcppDomainError();
    if (Value == -1)
        return RtcppRangeError(-RtcppInfinity());
    if (std::isinf(Value))
        return Value;

    double Sum = 1 + Value;

    if (Sum == 1)
        return Value;
    return std::log(Sum) * (Value / (Sum - 1));
}

double
std::_Rt_expm1(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value > 709.782712893384)
        return RtcppRangeError(RtcppInfinity());
    if (Value < -40)
        return -1.0;
    if (std::fabs(Value) >= 1)
        return std::exp(Value) - 1;

    double Exponential = std::exp(Value);

    if (Exponential == 1)
        return Value;

    double Less = Exponential - 1;

    if (Less == -1)
        return -1.0;
    return Less * Value / std::log(Exponential);
}

double
std::_Rt_acosh(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value < 1)
        return RtcppDomainError();
    if (Value > 268435456.0)
        return std::log(Value) + RtcppLn2;
    if (Value < 2)
    {
        double Offset = Value - 1;

        return _Rt_log1p(Offset + std::sqrt(2 * Offset + Offset * Offset));
    }
    return std::log(2 * Value - 1 / (Value + std::sqrt(Value * Value - 1)));
}

double
std::_Rt_asinh(
    double Value) noexcept
{
    double Magnitude = std::fabs(Value);
    double Result;

    if (std::isnan(Value) || std::isinf(Value) || Magnitude < 3.7252902984e-09)
        return Value;
    if (Magnitude > 268435456.0)
        Result = std::log(Magnitude) + RtcppLn2;
    else if (Magnitude > 2)
        Result = std::log(2 * Magnitude + 1 / (std::sqrt(Magnitude * Magnitude + 1) + Magnitude));
    else
        Result = _Rt_log1p(Magnitude + Magnitude * Magnitude / (1 + std::sqrt(1 + Magnitude * Magnitude)));
    return Value < 0 ? -Result : Result;
}

double
std::_Rt_atanh(
    double Value) noexcept
{
    double Magnitude = std::fabs(Value);
    double Result;

    if (std::isnan(Value) || Magnitude < 3.7252902984e-09)
        return Value;
    if (Magnitude > 1)
        return RtcppDomainError();
    if (Magnitude == 1)
        return RtcppRangeError(Value * RtcppInfinity());
    if (Magnitude < 0.5)
        Result = 0.5 * _Rt_log1p(2 * Magnitude + 2 * Magnitude * Magnitude / (1 - Magnitude));
    else
        Result = 0.5 * _Rt_log1p(2 * Magnitude / (1 - Magnitude));
    return Value < 0 ? -Result : Result;
}

double
std::_Rt_hypot3(
    double X,
    double Y,
    double Z) noexcept
{
    double A = std::fabs(X), B = std::fabs(Y), C = std::fabs(Z);

    if (std::isinf(A) || std::isinf(B) || std::isinf(C))
        return RtcppInfinity();
    if (std::isnan(A) || std::isnan(B) || std::isnan(C))
        return A + B + C;

    double Largest = A > B ? (A > C ? A : C) : (B > C ? B : C);
    double Scale = 1;

    if (Largest == 0)
        return 0.0;
    if (Largest > 0x1p500)
        Scale = 0x1p-600;
    else if (Largest < 0x1p-500)
        Scale = 0x1p600;

    A *= Scale;
    B *= Scale;
    C *= Scale;
    return RtcppCheckOverflow(std::sqrt(A * A + B * B + C * C) / Scale);
}

double
std::_Rt_nan(
    const char *Tag) noexcept
{
    unsigned long long Payload = 0;

    if (Tag && *Tag)
    {
        char *End;

        Payload = _strtoui64(Tag, &End, 0);
        if (*End)
            Payload = 0;
    }
    return RtcppFromBits(0x7FF8000000000000ULL | (Payload & 0x7FFFFFFFFFFFFULL));
}

/* Error functions */

/* exp(-x * x) without the rounding error of the square: the high half squares exactly */
static
double
RtcppExpMinusSquare(
    double Value)
{
    double High = RtcppFromBits(_Rt_double_bits(Value) & 0xFFFFFFFFF8000000ULL);
    double Low = Value - High;

    return std::exp(-High * High) * std::exp(-Low * (Value + High));
}

/* erfc for x >= 0.5, as exp(-x * x) times a fit of exp(x * x) erfc(x) */
static
double
RtcppErfcLarge(
    double Value)
{
    double Scaled;

    if (Value >= 27.5)
        return RtcppRangeError(0.0);
    if (Value < 1.5)
        Scaled = RTCPP_CHEBYSHEV(RtcppErfcx0, 0.5, 1.5, Value);
    else if (Value < 3)
        Scaled = RTCPP_CHEBYSHEV(RtcppErfcx1, 1.5, 3, Value);
    else if (Value < 6)
        Scaled = RTCPP_CHEBYSHEV(RtcppErfcx2, 3, 6, Value);
    else if (Value < 12)
        Scaled = RTCPP_CHEBYSHEV(RtcppErfcx3, 6, 12, Value);
    else
        Scaled = RTCPP_CHEBYSHEV(RtcppErfcx4, 12, 27.5, Value);

    double Result = Scaled * RtcppExpMinusSquare(Value);

    if (Result == 0)
        errno = ERANGE;
    return Result;
}

double
std::_Rt_erf(
    double Value) noexcept
{
    double Magnitude = std::fabs(Value);
    double Result;

    if (std::isnan(Value))
        return Value;
    if (Magnitude < 1)
        return Value * RTCPP_CHEBYSHEV(RtcppErfSmall, -1, 1, 2 * Value * Value - 1);
    if (Magnitude >= 6)
        Result = 1;
    else
        Result = 1 - RtcppErfcLarge(Magnitude);
    return Value < 0 ? -Result : Result;
}

double
std::_Rt_erfc(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value < -6)
        return 2.0;
    if (Value <= -0.5)
        return 2 - RtcppErfcLarge(-Value);
    if (Value < 0.5)
        return 1 - _Rt_erf(Value);
    if (std::isinf(Value))
        return 0.0;
    return RtcppErfcLarge(Value);
}

/* Gamma functions */

/* Stirling's series for log gamma(x) less its leading terms, for x >= 10 */
static
double
RtcppStirlingSeries(
    double Value)
{
    /* B(2k) / (2k (2k - 1)) for k = 1..9 */
    static const double Coefficients[] =
    {
        1.0 / 12, -1.0 / 360, 1.0 / 1260, -1.0 / 1680, 1.0 / 1188, -691.0 / 360360, 1.0 / 156,
        -3617.0 / 122400, 43867.0 / 244188,
    };
    double Inverse = 1 / Value;
    double Square = Inverse * Inverse;
    double Sum = 0;

    for (int Index = 8; Index >= 0; Index--)
        Sum = Sum * Square + Coefficients[Index];
    return Sum * Inverse;
}

/* log gamma on [0.5, 3], with its zeros at 1 and 2 factored out */
static
double
RtcppLogGammaCore(
    double Value)
{
    double Fit;

    if (Value < 1.5)
        Fit = RTCPP_CHEBYSHEV(RtcppLgammaLow, 0.5, 1.5, Value);
    else
        Fit = RTCPP_CHEBYSHEV(RtcppLgammaHigh, 1.5, 3, Value);
    return (Value - 1) * (Value - 2) * Fit;
}

/* Gamma for x >= 0.5 and below the overflow point */
static
double
RtcppGammaPositive(
    double Value)
{
    if (Value <= 3)
        return std::exp(RtcppLogGammaCore(Value));

    if (Value < 12)
    {
        double Reduced = Value;
        double Product = 1;

        /* Each step subtracts one exactly */
        while (Reduced > 3)
        {
            Reduced -= 1;
            Product *= Reduced;
        }
        return std::exp(RtcppLogGammaCore(Reduced)) * Product;
    }

    /* sqrt(2 pi) x^(x - 1/2) e^-x, with the power split in two to delay overflow */
    double Power = std::pow(Value, 0.5 * (Value - 0.5));

    return RtcppSqrt2Pi * (Power * std::exp(-Value)) * Power * std::exp(RtcppStirlingSeries(Value));
}

static
double
RtcppLogGammaPositive(
    double Value)
{
    if (Value < 0.5)
        return RtcppLogGammaCore(Value + 1) - std::log(Value);
    if (Value <= 3)
        return RtcppLogGammaCore(Value);
    if (Value < 12)
    {
        double Reduced = Value;
        double Product = 1;

        while (Reduced > 3)
        {
            Reduced -= 1;
            Product *= Reduced;
        }
        return RtcppLogGammaCore(Reduced) + std::log(Product);
    }
    return (Value - 0.5) * (std::log(Value) - 1) - 0.5 + RtcppHalfLog2Pi + RtcppStirlingSeries(Value);
}

double
std::_Rt_tgamma(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (std::isinf(Value))
        return Value > 0 ? Value : RtcppDomainError();
    if (Value == 0)
        return RtcppRangeError(_Rt_copysign(RtcppInfinity(), Value));
    if (Value < 0 && RtcppIsInteger(Value))
        return RtcppDomainError();
    if (Value > 171.61447887182298)
        return RtcppRangeError(RtcppInfinity());

    if (std::fabs(Value) < 5.551115123125783e-17)
        return RtcppCheckOverflow(1 / Value);
    if (Value > 0)
    {
        if (Value < 0.5)
            return std::exp(RtcppLogGammaCore(Value + 1)) / Value;
        return RtcppGammaPositive(Value);
    }

    /* Reflection: gamma(x) gamma(-x) = -pi / (x sin(pi x)) */
    double Sine = RtcppSinPi(Value);

    double Reflected = -RtcppPi / (Value * Sine);

    if (Value > -170)
        return Reflected / RtcppGammaPositive(-Value);
    if (Value < -200)
        return RtcppRangeError(_Rt_copysign(0.0, Sine));

    /* gamma(-x) overflows here, so divide by its Stirling factors one at a time */
    double Magnitude = -Value;
    double Power = std::pow(Magnitude, 0.5 * (Magnitude - 0.5));
    double Rest = RtcppSqrt2Pi * (Power * std::exp(Value)) * std::exp(RtcppStirlingSeries(Magnitude));
    double Result = Reflected / Rest / Power;

    if (Result == 0)
        errno = ERANGE;
    return Result;
}

double
std::_Rt_lgamma(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (std::isinf(Value))
        return RtcppInfinity();
    if (Value <= 0 && RtcppIsInteger(Value))
        return RtcppRangeError(RtcppInfinity());
    if (std::fabs(Value) < 5.551115123125783e-17)
        return -std::log(std::fabs(Value));
    if (Value > 0)
        return RtcppCheckOverflow(RtcppLogGammaPositive(Value));

    double Sine = RtcppSinPi(Value);

    return std::log(RtcppPi / std::fabs(Value * Sine)) - RtcppLogGammaPositive(-Value);
}

/* Digamma, only accurate enough to correct a rounded argument */
static
double
RtcppDigamma(
    double Value)
{
    double Result = 0;

    while (Value < 6)
    {
        Result -= 1 / Value;
        Value += 1;
    }

    double Square = 1 / (Value * Value);

    return Result + std::log(Value) - 0.5 / Value - Square * (1.0 / 12 - Square * (1.0 / 120 - Square / 252));
}

double
std::_Rt_beta(
    double X,
    double Y) noexcept
{
    if (std::isnan(X) || std::isnan(Y))
        return X + Y;
    if (X <= 0 || Y <= 0)
        return RtcppDomainError();

    double Small = X < Y ? X : Y;
    double Large = X < Y ? Y : X;
    double Sum = Small + Large;

    if (Sum < 171)
    {
        /* The rounding error of the sum shifts gamma(sum) by digamma(sum) times that error */
        double Virtual = Sum - Large;
        double Error = (Large - (Sum - Virtual)) + (Small - Virtual);
        double Result = _Rt_tgamma(Small) * (_Rt_tgamma(Large) / _Rt_tgamma(Sum));

        return RtcppCheckOverflow(Result * (1 - RtcppDigamma(Sum) * Error));
    }

    /* log(gamma(b) / gamma(a + b)) from Stirling, written to avoid the cancellation */
    double LogRatio = -(Large - 0.5) * _Rt_log1p(Small / Large) - Small * std::log(Sum) + Small +
                      RtcppStirlingSeries(Large) - RtcppStirlingSeries(Sum);
    double Result;

    if (Small <= 20 && LogRatio > -700)
    {
        Result = _Rt_tgamma(Small) * std::exp(LogRatio);
    }
    else
    {
        /* Both large: the log1p terms measure a / (a + b) and b / (a + b) without forming the sum */
        double Log = -(Small - 0.5) * _Rt_log1p(Large / Small) - (Large - 0.5) * _Rt_log1p(Small / Large) +
                     0.5 * std::log(2 * RtcppPi / Sum) + RtcppStirlingSeries(Small) + RtcppStirlingSeries(Large) -
                     RtcppStirlingSeries(Sum);

        Result = std::exp(Log);
    }
    if (Result == 0)
        errno = ERANGE;
    return Result;
}

/* Exponential integral */

static
double
RtcppEiSeries(
    double Value)
{
    double Term = 1;
    double Sum = 0;

    for (int Index = 1; Index < 500; Index++)
    {
        Term *= Value / Index;

        double Contribution = Term / Index;

        Sum += Contribution;
        if (std::fabs(Contribution) < RtcppEpsilon * 0.25 * std::fabs(Sum))
            break;
    }
    return Sum;
}

/* x e^-x Ei(x) or x e^x E1(x) for 1 <= x < 64, from one fit per binade */
static
double
RtcppExponentialFit(
    double Value,
    bool Positive)
{
    static const double *const EiFits[] = {RtcppEiFit0, RtcppEiFit1, RtcppEiFit2, RtcppEiFit3, RtcppEiFit4, RtcppEiFit5};
    static const double *const E1Fits[] = {RtcppE1Fit0, RtcppE1Fit1, RtcppE1Fit2, RtcppE1Fit3, RtcppE1Fit4, RtcppE1Fit5};
    static const int EiCounts[] =
    {
        sizeof(RtcppEiFit0) / sizeof(double), sizeof(RtcppEiFit1) / sizeof(double), sizeof(RtcppEiFit2) / sizeof(double),
        sizeof(RtcppEiFit3) / sizeof(double), sizeof(RtcppEiFit4) / sizeof(double), sizeof(RtcppEiFit5) / sizeof(double),
    };
    static const int E1Counts[] =
    {
        sizeof(RtcppE1Fit0) / sizeof(double), sizeof(RtcppE1Fit1) / sizeof(double), sizeof(RtcppE1Fit2) / sizeof(double),
        sizeof(RtcppE1Fit3) / sizeof(double), sizeof(RtcppE1Fit4) / sizeof(double), sizeof(RtcppE1Fit5) / sizeof(double),
    };
    int Index = RtcppExponentOf(Value);
    double Low = std::ldexp(1.0, Index);

    if (Positive)
        return RtcppChebyshev(EiFits[Index], EiCounts[Index], Low, 2 * Low, Value);
    return RtcppChebyshev(E1Fits[Index], E1Counts[Index], Low, 2 * Low, Value);
}

/* Asymptotic series sum k! / (sign x)^k, stopped at its smallest term */
static
double
RtcppExponentialAsymptotic(
    double Value,
    double Sign)
{
    double Term = 1;
    double Sum = 1;

    for (int Index = 1; Index < 200; Index++)
    {
        double Next = Term * Index / Value;

        if (Next > Term)
            break;
        Term = Next;
        Sum += (Index & 1) ? Sign * Term : Term;
        if (Term < RtcppEpsilon * 0.25 * Sum)
            break;
    }
    return Sum;
}

static
double
RtcppEiPositive(
    double Value)
{
    if (Value >= 0.2 && Value < 0.6)
    {
        double Offset = (Value - RtcppEiZeroHigh) - RtcppEiZeroLow;

        return Offset * RTCPP_CHEBYSHEV(RtcppEiRoot, 0.2, 0.6, Value);
    }
    if (Value < 1)
        return RtcppEuler + std::log(Value) + RtcppEiSeries(Value);

    double Scaled = Value < 64 ? RtcppExponentialFit(Value, true) : RtcppExponentialAsymptotic(Value, 1);
    double Half = std::exp(0.5 * Value);

    return RtcppCheckOverflow(Half / Value * Scaled * Half);
}

static
double
RtcppE1(
    double Value)
{
    if (Value <= 1)
        return -RtcppEuler - std::log(Value) - RtcppEiSeries(-Value);

    double Scaled = Value < 64 ? RtcppExponentialFit(Value, false) : RtcppExponentialAsymptotic(Value, -1);

    return std::exp(-Value) / Value * Scaled;
}

double
std::_Rt_expint(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value == 0)
        return RtcppRangeError(-RtcppInfinity());
    if (std::isinf(Value))
        return Value > 0 ? Value : -0.0;
    if (Value > 0)
        return RtcppEiPositive(Value);
    return -RtcppE1(-Value);
}

/* Riemann zeta */

/* Euler-Maclaurin summation with ten explicit terms, for s >= 2 */
static
double
RtcppZetaSum(
    double Value)
{
    const double Count = 10;
    double Sum = 0;

    for (int Index = 9; Index >= 1; Index--)
        Sum += std::pow(static_cast<double>(Index), -Value);

    double Power = std::pow(Count, -Value);

    Sum += Count * Power / (Value - 1) + 0.5 * Power;

    double Factor = Value * Power / Count;

    for (int Index = 0; Index < 15; Index++)
    {
        double Term = RtcppBernoulliRatio[Index] * Factor;

        Sum += Term;
        if (std::fabs(Term) < 0.25 * RtcppEpsilon * Sum)
            break;
        Factor *= (Value + 2 * Index + 1) * (Value + 2 * Index + 2) / (Count * Count);
    }
    return Sum;
}

double
std::_Rt_riemann_zeta(
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value == 1)
        return RtcppRangeError(RtcppInfinity());
    if (Value == RtcppInfinity())
        return 1.0;
    if (Value >= 2)
        return RtcppZetaSum(Value);
    if (Value >= -1)
        return 1 / (Value - 1) + RTCPP_CHEBYSHEV(RtcppZetaCenter, -1, 2, Value);
    if (Value == -RtcppInfinity())
        return RtcppDomainError();

    /* Reflection: zeta(s) = 2 (2 pi)^(s - 1) sin(pi s / 2) gamma(1 - s) zeta(1 - s) */
    double Sine = RtcppSinPi(0.5 * Value);
    double Mirror = 1 - Value;

    if (Sine == 0)
        return 0.0;
    if (Mirror < 170)
    {
        double Gamma = -Value * RtcppGammaPositive(-Value);

        return RtcppCheckOverflow(2 * std::pow(2 * RtcppPi, Value - 1) * Sine * Gamma * RtcppZetaSum(Mirror));
    }

    double Log = RtcppLn2 + (Value - 1) * std::log(2 * RtcppPi) + std::log(std::fabs(Sine)) + std::log(-Value) +
                 RtcppLogGammaPositive(-Value) + std::log(RtcppZetaSum(Mirror));

    return RtcppCheckOverflow(Sine < 0 ? -std::exp(Log) : std::exp(Log));
}

/* Orthogonal polynomials, by their three term recurrences */

double
std::_Rt_legendre(
    unsigned Degree,
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (std::fabs(Value) > 1)
        return RtcppDomainError();

    double Previous = 1, Current = Value;

    if (Degree == 0)
        return 1.0;
    for (unsigned Index = 1; Index < Degree; Index++)
    {
        double Next = ((2 * Index + 1) * Value * Current - Index * Previous) / (Index + 1);

        Previous = Current;
        Current = Next;
    }
    return Current;
}

double
std::_Rt_assoc_legendre(
    unsigned Degree,
    unsigned Order,
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (std::fabs(Value) > 1)
        return RtcppDomainError();
    if (Order > Degree)
        return 0.0;

    /* P(m, m) = (2m - 1)!! (1 - x^2)^(m/2), without the Condon-Shortley phase */
    double Sine = std::sqrt((1 - Value) * (1 + Value));
    double Previous = 1;

    for (unsigned Index = 1; Index <= Order; Index++)
        Previous *= (2.0 * Index - 1) * Sine;
    if (Degree == Order)
        return Previous;

    double Current = Value * (2.0 * Order + 1) * Previous;

    for (unsigned Index = Order + 2; Index <= Degree; Index++)
    {
        double Next = (Value * (2.0 * Index - 1) * Current - (Index + Order - 1.0) * Previous) / (Index - Order);

        Previous = Current;
        Current = Next;
    }
    return Current;
}

double
std::_Rt_sph_legendre(
    unsigned Degree,
    unsigned Order,
    double Theta) noexcept
{
    if (std::isnan(Theta))
        return Theta;
    if (Order > Degree)
        return 0.0;

    double Cosine = std::cos(Theta);
    double Sine = std::fabs(std::sin(Theta));

    /* Normalized start value, kept as mantissa times 2^Scale so a tiny sine cannot underflow it */
    double Log = 0.5 * std::log((2.0 * Order + 1) / (4 * RtcppPi));

    for (unsigned Index = 1; Index <= Order; Index++)
        Log += 0.5 * std::log((2.0 * Index - 1) / (2.0 * Index));
    if (Order > 0)
    {
        if (Sine == 0)
            return 0.0;
        Log += Order * std::log(Sine);
    }

    long Scale = static_cast<long>(std::floor(Log / RtcppLn2));
    double Previous = std::exp(Log - Scale * RtcppLn2);

    if (Order & 1)
        Previous = -Previous;
    if (Degree == Order)
        return _Rt_scalbln(Previous, Scale);

    double Current = Cosine * std::sqrt(2.0 * Order + 3) * Previous;

    for (unsigned Index = Order + 2; Index <= Degree; Index++)
    {
        double Degree2 = static_cast<double>(Index) * Index;
        double Order2 = static_cast<double>(Order) * Order;
        double Lower2 = static_cast<double>(Index - 1) * (Index - 1);
        double Next = std::sqrt((4 * Degree2 - 1) / (Degree2 - Order2)) *
                      (Cosine * Current - std::sqrt((Lower2 - Order2) / (4 * Lower2 - 1)) * Previous);

        Previous = Current;
        Current = Next;
        if (std::fabs(Current) > 0x1p500)
        {
            Current *= 0x1p-500;
            Previous *= 0x1p-500;
            Scale += 500;
        }
    }
    return _Rt_scalbln(Current, Scale);
}

double
std::_Rt_laguerre(
    unsigned Degree,
    double Value) noexcept
{
    return _Rt_assoc_laguerre(Degree, 0, Value);
}

double
std::_Rt_assoc_laguerre(
    unsigned Degree,
    unsigned Order,
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Value < 0)
        return RtcppDomainError();
    if (Degree == 0)
        return 1.0;

    double Previous = 1, Current = 1.0 + Order - Value;

    for (unsigned Index = 1; Index < Degree; Index++)
    {
        double Next = ((2.0 * Index + 1 + Order - Value) * Current - (Index + static_cast<double>(Order)) * Previous) /
                      (Index + 1);

        Previous = Current;
        Current = Next;
    }
    return Current;
}

double
std::_Rt_hermite(
    unsigned Degree,
    double Value) noexcept
{
    if (std::isnan(Value))
        return Value;
    if (Degree == 0)
        return 1.0;

    double Previous = 1, Current = 2 * Value;

    for (unsigned Index = 1; Index < Degree; Index++)
    {
        double Next = 2 * Value * Current - 2.0 * Index * Previous;

        Previous = Current;
        Current = Next;
    }
    return Current;
}

/* Elliptic integrals, by Carlson's symmetric forms */

static
double
RtcppCarlsonRF(
    double X,
    double Y,
    double Z)
{
    double Mean = (X + Y + Z) / 3;
    double Start = Mean;
    double Spread = std::fabs(Mean - X);
    double Power = 1;

    if (std::fabs(Mean - Y) > Spread)
        Spread = std::fabs(Mean - Y);
    if (std::fabs(Mean - Z) > Spread)
        Spread = std::fabs(Mean - Z);
    Spread *= 400;

    double OriginalX = X, OriginalY = Y;

    for (int Step = 0; Step < 100 && Spread * Power >= std::fabs(Mean); Step++)
    {
        double RootX = std::sqrt(X), RootY = std::sqrt(Y), RootZ = std::sqrt(Z);
        double Lambda = RootX * RootY + RootX * RootZ + RootY * RootZ;

        X = (X + Lambda) / 4;
        Y = (Y + Lambda) / 4;
        Z = (Z + Lambda) / 4;
        Mean = (Mean + Lambda) / 4;
        Power /= 4;
    }

    double DeltaX = (Start - OriginalX) * Power / Mean;
    double DeltaY = (Start - OriginalY) * Power / Mean;
    double DeltaZ = -DeltaX - DeltaY;
    double E2 = DeltaX * DeltaY - DeltaZ * DeltaZ;
    double E3 = DeltaX * DeltaY * DeltaZ;

    return (1 - E2 / 10 + E3 / 14 + E2 * E2 / 24 - 3 * E2 * E3 / 44) / std::sqrt(Mean);
}

static
double
RtcppCarlsonRD(
    double X,
    double Y,
    double Z)
{
    double Mean = (X + Y + 3 * Z) / 5;
    double Start = Mean;
    double Spread = std::fabs(Mean - X);
    double Power = 1;
    double Sum = 0;

    if (std::fabs(Mean - Y) > Spread)
        Spread = std::fabs(Mean - Y);
    if (std::fabs(Mean - Z) > Spread)
        Spread = std::fabs(Mean - Z);
    Spread *= 600;

    double OriginalX = X, OriginalY = Y;

    for (int Step = 0; Step < 100 && Spread * Power >= std::fabs(Mean); Step++)
    {
        double RootX = std::sqrt(X), RootY = std::sqrt(Y), RootZ = std::sqrt(Z);
        double Lambda = RootX * RootY + RootX * RootZ + RootY * RootZ;

        Sum += Power / (RootZ * (Z + Lambda));
        X = (X + Lambda) / 4;
        Y = (Y + Lambda) / 4;
        Z = (Z + Lambda) / 4;
        Mean = (Mean + Lambda) / 4;
        Power /= 4;
    }

    double DeltaX = (Start - OriginalX) * Power / Mean;
    double DeltaY = (Start - OriginalY) * Power / Mean;
    double DeltaZ = -(DeltaX + DeltaY) / 3;
    double Product = DeltaX * DeltaY;
    double E2 = Product - 6 * DeltaZ * DeltaZ;
    double E3 = (3 * Product - 8 * DeltaZ * DeltaZ) * DeltaZ;
    double E4 = 3 * (Product - DeltaZ * DeltaZ) * DeltaZ * DeltaZ;
    double E5 = Product * DeltaZ * DeltaZ * DeltaZ;
    double Series = 1 - 3 * E2 / 14 + E3 / 6 + 9 * E2 * E2 / 88 - 3 * E4 / 22 - 9 * E2 * E3 / 52 + 3 * E5 / 26;

    return Power * Series / (Mean * std::sqrt(Mean)) + 3 * Sum;
}

/* R_C(1, 1 + t) */
static
double
RtcppCarlsonRCOne(
    double T)
{
    if (std::fabs(T) < 1e-4)
        return 1 - T / 3 + T * T / 5 - T * T * T / 7 + T * T * T * T / 9;
    if (T > 0)
    {
        double Root = std::sqrt(T);

        return std::atan(Root) / Root;
    }

    double Root = std::sqrt(-T);

    return std::_Rt_atanh(Root) / Root;
}

static
double
RtcppCarlsonRJ(
    double X,
    double Y,
    double Z,
    double P)
{
    double Mean = (X + Y + Z + 2 * P) / 5;
    double Start = Mean;
    double Delta = (P - X) * (P - Y) * (P - Z);
    double Spread = std::fabs(Mean - X);
    double Power = 1;
    double Sum = 0;

    if (std::fabs(Mean - Y) > Spread)
        Spread = std::fabs(Mean - Y);
    if (std::fabs(Mean - Z) > Spread)
        Spread = std::fabs(Mean - Z);
    if (std::fabs(Mean - P) > Spread)
        Spread = std::fabs(Mean - P);
    Spread *= 600;

    double OriginalX = X, OriginalY = Y, OriginalZ = Z;

    for (int Step = 0; Step < 100 && Spread * Power >= std::fabs(Mean); Step++)
    {
        double RootX = std::sqrt(X), RootY = std::sqrt(Y), RootZ = std::sqrt(Z), RootP = std::sqrt(P);
        double Lambda = RootX * RootY + RootX * RootZ + RootY * RootZ;
        double D = (RootP + RootX) * (RootP + RootY) * (RootP + RootZ);
        double E = Delta * Power * Power * Power / (D * D);

        Sum += Power / D * RtcppCarlsonRCOne(E);
        X = (X + Lambda) / 4;
        Y = (Y + Lambda) / 4;
        Z = (Z + Lambda) / 4;
        P = (P + Lambda) / 4;
        Mean = (Mean + Lambda) / 4;
        Power /= 4;
    }

    double DeltaX = (Start - OriginalX) * Power / Mean;
    double DeltaY = (Start - OriginalY) * Power / Mean;
    double DeltaZ = (Start - OriginalZ) * Power / Mean;
    double DeltaP = -(DeltaX + DeltaY + DeltaZ) / 2;
    double Product = DeltaX * DeltaY * DeltaZ;
    double E2 = DeltaX * DeltaY + DeltaX * DeltaZ + DeltaY * DeltaZ - 3 * DeltaP * DeltaP;
    double E3 = Product + 2 * E2 * DeltaP + 4 * DeltaP * DeltaP * DeltaP;
    double E4 = (2 * Product + E2 * DeltaP + 3 * DeltaP * DeltaP * DeltaP) * DeltaP;
    double E5 = Product * DeltaP * DeltaP;
    double Series = 1 - 3 * E2 / 14 + E3 / 6 + 9 * E2 * E2 / 88 - 3 * E4 / 22 - 9 * E2 * E3 / 52 + 3 * E5 / 26;

    return Power * Series / (Mean * std::sqrt(Mean)) + 6 * Sum;
}

double
std::_Rt_comp_ellint_1(
    double K) noexcept
{
    if (std::isnan(K))
        return K;
    if (std::fabs(K) > 1)
        return RtcppDomainError();
    if (std::fabs(K) == 1)
        return RtcppRangeError(RtcppInfinity());
    return RtcppCarlsonRF(0, (1 - K) * (1 + K), 1);
}

double
std::_Rt_comp_ellint_2(
    double K) noexcept
{
    if (std::isnan(K))
        return K;
    if (std::fabs(K) > 1)
        return RtcppDomainError();
    if (std::fabs(K) == 1)
        return 1.0;

    double Complement = (1 - K) * (1 + K);

    return RtcppCarlsonRF(0, Complement, 1) - K * K / 3 * RtcppCarlsonRD(0, Complement, 1);
}

double
std::_Rt_comp_ellint_3(
    double K,
    double Nu) noexcept
{
    if (std::isnan(K) || std::isnan(Nu))
        return K + Nu;
    if (std::fabs(K) > 1 || Nu > 1)
        return RtcppDomainError();
    if (std::fabs(K) == 1 || Nu == 1)
        return RtcppRangeError(RtcppInfinity());

    double Complement = (1 - K) * (1 + K);

    return RtcppCarlsonRF(0, Complement, 1) + Nu / 3 * RtcppCarlsonRJ(0, Complement, 1, 1 - Nu);
}

/* Splits phi into n pi plus a remainder in [-pi/2, pi/2] */
static
double
RtcppReduceAmplitude(
    double Phi,
    double *Periods)
{
    double Count = std::_Rt_round(Phi / RtcppPi);

    *Periods = Count;
    return (Phi - Count * RtcppPi) - Count * RtcppPiLow;
}

double
std::_Rt_ellint_1(
    double K,
    double Phi) noexcept
{
    if (std::isnan(K) || std::isnan(Phi))
        return K + Phi;
    if (std::fabs(K) > 1)
        return RtcppDomainError();

    double Periods;
    double Reduced = RtcppReduceAmplitude(Phi, &Periods);
    double Sine = std::sin(Reduced), Cosine = std::cos(Reduced);
    double Result = Sine * RtcppCarlsonRF(Cosine * Cosine, (1 - K * Sine) * (1 + K * Sine), 1);

    if (Periods != 0)
        Result += 2 * Periods * _Rt_comp_ellint_1(K);
    return Result;
}

double
std::_Rt_ellint_2(
    double K,
    double Phi) noexcept
{
    if (std::isnan(K) || std::isnan(Phi))
        return K + Phi;
    if (std::fabs(K) > 1)
        return RtcppDomainError();

    double Periods;
    double Reduced = RtcppReduceAmplitude(Phi, &Periods);
    double Sine = std::sin(Reduced), Cosine = std::cos(Reduced);
    double C2 = Cosine * Cosine;
    double D = (1 - K * Sine) * (1 + K * Sine);
    double Result = Sine * RtcppCarlsonRF(C2, D, 1);

    if (Sine != 0)
        Result -= K * K / 3 * Sine * Sine * Sine * RtcppCarlsonRD(C2, D, 1);
    if (Periods != 0)
        Result += 2 * Periods * _Rt_comp_ellint_2(K);
    return Result;
}

double
std::_Rt_ellint_3(
    double K,
    double Nu,
    double Phi) noexcept
{
    if (std::isnan(K) || std::isnan(Nu) || std::isnan(Phi))
        return K + Nu + Phi;
    if (std::fabs(K) > 1)
        return RtcppDomainError();

    double Periods;
    double Reduced = RtcppReduceAmplitude(Phi, &Periods);
    double Sine = std::sin(Reduced), Cosine = std::cos(Reduced);
    double Characteristic = 1 - Nu * Sine * Sine;

    /* The integrand has a pole inside the range once nu sin^2 reaches 1 */
    if (Characteristic <= 0 || (Periods != 0 && Nu >= 1))
        return RtcppDomainError();

    double C2 = Cosine * Cosine;
    double D = (1 - K * Sine) * (1 + K * Sine);
    double Result = Sine * RtcppCarlsonRF(C2, D, 1);

    if (Sine != 0)
        Result += Nu / 3 * Sine * Sine * Sine * RtcppCarlsonRJ(C2, D, 1, Characteristic);
    if (Periods != 0)
        Result += 2 * Periods * _Rt_comp_ellint_3(K, Nu);
    return Result;
}

/* Bessel functions */

/* Hankel's expansion, used once x is large and nu squared is at most 4x, so no term exceeds two */
static
void
RtcppBesselJYAsymptotic(
    double Nu,
    double X,
    double *J,
    double *Y)
{
    double Shift = 4 * Nu * Nu;
    double P = 1, Q = 0, Term = 1;

    for (int Index = 1; Index < 200; Index++)
    {
        double Odd = 2.0 * Index - 1;
        double Next = Term * (Shift - Odd * Odd) / (8 * Index * X);

        if (std::fabs(Next) > std::fabs(Term) && Odd > 2 * Nu)
            break;
        Term = Next;

        double Signed = ((Index / 2) & 1) ? -Term : Term;

        if (Index & 1)
            Q += Signed;
        else
            P += Signed;
        if (std::fabs(Term) < 0.25 * RtcppEpsilon)
            break;
    }

    /* cos and sin of x - (nu / 2 + 1 / 4) pi, expanded so x itself is reduced exactly */
    double Phase = 0.5 * Nu + 0.25;
    double CosPhase = RtcppCosPi(Phase), SinPhase = RtcppSinPi(Phase);
    double CosX = std::cos(X), SinX = std::sin(X);
    double CosOmega = CosX * CosPhase + SinX * SinPhase;
    double SinOmega = SinX * CosPhase - CosX * SinPhase;
    double Factor = std::sqrt(2 / (RtcppPi * X));

    *J = Factor * (P * CosOmega - Q * SinOmega);
    *Y = Factor * (P * SinOmega + Q * CosOmega);
}

/* Temme's gamma combinations: 1/gamma(1 - mu) and 1/gamma(1 + mu) as their half sum and half difference over mu */
static
void
RtcppTemmeGammas(
    double Mu,
    double *Gamma1,
    double *Gamma2)
{
    const int Count = static_cast<int>(sizeof(RtcppRgammaTaylor) / sizeof(RtcppRgammaTaylor[0]));
    double Square = Mu * Mu;
    double Even = 0, Odd = 0;

    for (int Index = (Count - 1) & ~1; Index >= 0; Index -= 2)
        Even = Even * Square + RtcppRgammaTaylor[Index];
    for (int Index = ((Count - 2) | 1); Index >= 1; Index -= 2)
        Odd = Odd * Square + RtcppRgammaTaylor[Index];

    *Gamma1 = -Odd;
    *Gamma2 = Even;
}

/* Temme's series for Y(mu) and Y(mu + 1), |mu| <= 1/2 and x <= 2 */
static
void
RtcppBesselYTemme(
    double Mu,
    double X,
    double *Y0,
    double *Y1)
{
    double Gamma1, Gamma2;

    RtcppTemmeGammas(Mu, &Gamma1, &Gamma2);

    double Half = 0.5 * X;
    double PiMu = RtcppPi * Mu;
    double Ratio = std::fabs(PiMu) < RtcppEpsilon ? 1 : PiMu / std::sin(PiMu);
    double LogTerm = -std::log(Half);
    double Sigma = Mu * LogTerm;
    double SinhRatio = std::fabs(Sigma) < RtcppEpsilon ? 1 : std::sinh(Sigma) / Sigma;
    double F = (2 / RtcppPi) * Ratio * (Gamma1 * std::cosh(Sigma) + Gamma2 * SinhRatio * LogTerm);
    double Power = std::exp(Sigma);
    double P = Power / (RtcppPi * (Gamma2 - Mu * Gamma1));
    double Q = 1 / (Power * RtcppPi * (Gamma2 + Mu * Gamma1));
    double HalfPiMu = 0.5 * PiMu;
    double SinRatio = std::fabs(HalfPiMu) < RtcppEpsilon ? 1 : std::sin(HalfPiMu) / HalfPiMu;
    double R = RtcppPi * HalfPiMu * SinRatio * SinRatio;
    double C = 1;
    double D = -Half * Half;
    double Sum = F + R * Q;
    double Sum1 = P;

    for (int Index = 1; Index < 1000; Index++)
    {
        F = (Index * F + P + Q) / (Index * Index - Mu * Mu);
        C *= D / Index;
        P /= Index - Mu;
        Q /= Index + Mu;

        double Delta = C * (F + R * Q);

        Sum += Delta;
        Sum1 += C * P - Index * Delta;
        if (std::fabs(Delta) < (1 + std::fabs(Sum)) * RtcppEpsilon)
            break;
    }
    *Y0 = -Sum;
    *Y1 = -Sum1 * 2 / X;
}

/* Temme's series for K(mu) and K(mu + 1), |mu| <= 1/2 and x <= 2 */
static
void
RtcppBesselKTemme(
    double Mu,
    double X,
    double *K0,
    double *K1)
{
    double Gamma1, Gamma2;

    RtcppTemmeGammas(Mu, &Gamma1, &Gamma2);

    double Half = 0.5 * X;
    double PiMu = RtcppPi * Mu;
    double Ratio = std::fabs(PiMu) < RtcppEpsilon ? 1 : PiMu / std::sin(PiMu);
    double LogTerm = -std::log(Half);
    double Sigma = Mu * LogTerm;
    double SinhRatio = std::fabs(Sigma) < RtcppEpsilon ? 1 : std::sinh(Sigma) / Sigma;
    double F = Ratio * (Gamma1 * std::cosh(Sigma) + Gamma2 * SinhRatio * LogTerm);
    double Power = std::exp(Sigma);
    double P = 0.5 * Power / (Gamma2 - Mu * Gamma1);
    double Q = 0.5 / (Power * (Gamma2 + Mu * Gamma1));
    double C = 1;
    double D = Half * Half;
    double Sum = F;
    double Sum1 = P;

    for (int Index = 1; Index < 1000; Index++)
    {
        F = (Index * F + P + Q) / (Index * Index - Mu * Mu);
        C *= D / Index;
        P /= Index - Mu;
        Q /= Index + Mu;

        double Delta = C * F;

        Sum += Delta;
        Sum1 += C * (P - Index * F);
        if (std::fabs(Delta) < std::fabs(Sum) * RtcppEpsilon)
            break;
    }
    *K0 = Sum;
    *K1 = Sum1 * 2 / X;
}

/* e^x K(mu) and e^x K(mu + 1) for x > 1, by the trapezoidal rule on the integral of e^-x(cosh t - 1) cosh(mu t) */
static
void
RtcppBesselKIntegral(
    double Mu,
    double X,
    double *K0,
    double *K1)
{
    /* The integrand is analytic for |Im t| < pi / 2, so the error falls like e^(0.46 x - 2 pi / step) */
    double Step = 2 * RtcppPi / (0.46 * X + 45);
    double Sum0 = 0.5, Sum1 = 0.5;

    for (int Index = 1; Index < 100000; Index++)
    {
        double T = Index * Step;
        double SinhHalf = std::sinh(0.5 * T);
        double Weight = std::exp(-2 * X * SinhHalf * SinhHalf);
        double Term1 = Weight * std::cosh((Mu + 1) * T);

        Sum0 += Weight * std::cosh(Mu * T);
        Sum1 += Term1;
        if (Term1 < 0.25 * RtcppEpsilon * Sum1)
            break;
    }
    *K0 = Step * Sum0;
    *K1 = Step * Sum1;
}

/* Continued fraction for C'(nu) / C(nu): sign -1 for J, +1 for I; reports the sign of J(nu) */
static
double
RtcppBesselRatio(
    double Nu,
    double X,
    double Sign,
    double *Parity)
{
    const double Tiny = 1e-300;
    double F = Nu / X;
    double C, D = 0;

    if (F == 0)
        F = Tiny;
    C = F;
    *Parity = 1;
    for (int Index = 1; Index < 10000000; Index++)
    {
        double B = 2 * (Nu + Index) / X;

        D = B + Sign * D;
        if (D == 0)
            D = Tiny;
        C = B + Sign / C;
        if (C == 0)
            C = Tiny;
        D = 1 / D;

        double Delta = C * D;

        F *= Delta;
        if (D < 0)
            *Parity = -*Parity;
        if (std::fabs(Delta - 1) < RtcppEpsilon)
            break;
    }
    return F;
}

/* Complex reciprocal, scaled so the squared norm cannot underflow or overflow */
static
void
RtcppComplexInverse(
    double Real,
    double Imag,
    double *OutReal,
    double *OutImag)
{
    if (std::fabs(Real) >= std::fabs(Imag))
    {
        double Ratio = Imag / Real;
        double Denominator = Real + Imag * Ratio;

        *OutReal = 1 / Denominator;
        *OutImag = -Ratio / Denominator;
    }
    else
    {
        double Ratio = Real / Imag;
        double Denominator = Real * Ratio + Imag;

        *OutReal = Ratio / Denominator;
        *OutImag = -1 / Denominator;
    }
}

/* Steed's continued fraction for (J' + iY') / (J + iY) at order mu, x >= 2 */
static
void
RtcppBesselSteed(
    double Mu,
    double X,
    double *P,
    double *Q)
{
    /* T = a1 / (b1 + a2 / (b2 + ...)) with a(k) = (k - 1/2)^2 - mu^2 and b(k) = 2 (x + ik); Lentz runs on the denominator */
    double FReal = 2 * X, FImag = 2;
    double CReal = FReal, CImag = FImag;
    double DReal = 0, DImag = 0;

    for (int Index = 2; Index < 100000; Index++)
    {
        double A = (Index - 0.5) * (Index - 0.5) - Mu * Mu;
        double BReal = 2 * X, BImag = 2.0 * Index;
        double InverseReal, InverseImag;

        RtcppComplexInverse(BReal + A * DReal, BImag + A * DImag, &DReal, &DImag);
        RtcppComplexInverse(CReal, CImag, &InverseReal, &InverseImag);
        CReal = BReal + A * InverseReal;
        CImag = BImag + A * InverseImag;

        double DeltaReal = CReal * DReal - CImag * DImag;
        double DeltaImag = CReal * DImag + CImag * DReal;
        double NewReal = FReal * DeltaReal - FImag * DeltaImag;

        FImag = FReal * DeltaImag + FImag * DeltaReal;
        FReal = NewReal;
        if (std::fabs(DeltaReal - 1) + std::fabs(DeltaImag) < RtcppEpsilon)
            break;
    }

    double First = 0.25 - Mu * Mu;
    double TReal, TImag;

    RtcppComplexInverse(FReal, FImag, &TReal, &TImag);
    TReal *= First;
    TImag *= First;

    /* p + iq = -1 / 2x + i + (i / x) T */
    *P = -0.5 / X - TImag / X;
    *Q = 1 + TReal / X;
}

/* Power series for J (sign -1) or I (sign +1), for x <= 2 or x * x < nu + 1 where the terms shrink fast */
static
double
RtcppBesselSeries(
    double Nu,
    double X,
    double Sign)
{
    double Quarter = Sign * 0.25 * X * X;
    double Term = 1, Sum = 1;

    for (int Index = 1; Index < 500; Index++)
    {
        Term *= Quarter / (Index * (Nu + Index));
        Sum += Term;
        if (std::fabs(Term) < 0.25 * RtcppEpsilon * std::fabs(Sum))
            break;
    }

    /* (x / 2)^nu / gamma(nu + 1), with gamma(nu + 1) = nu gamma(nu) to keep the argument exact */
    double Lead;

    if (Nu == 0)
        Lead = 1;
    else if (Nu < 170)
        Lead = std::pow(0.5 * X, Nu) / (Nu * std::_Rt_tgamma(Nu));
    else
        Lead = std::exp(Nu * std::log(0.5 * X) - std::log(Nu) - std::_Rt_lgamma(Nu));
    return Lead * Sum;
}

static
bool
RtcppUseSeries(
    double Nu,
    double X)
{
    return X <= 2 || X * X < Nu + 1;
}

/* J(nu, x) and Y(nu, x) for nu >= 0 and x > 0 */
static
void
RtcppBesselJY(
    double Nu,
    double X,
    double *J,
    double *Y)
{
    if (X >= 25 && Nu * Nu <= 4 * X)
    {
        RtcppBesselJYAsymptotic(Nu, X, J, Y);
        return;
    }

    long Count;
    double Mu, YMu, YMu1;

    if (X < 2)
    {
        /* Temme's series gives Y at mu in [-1/2, 1/2); J comes from its own series */
        Count = static_cast<long>(Nu + 0.5);
        Mu = Nu - Count;
        RtcppBesselYTemme(Mu, X, &YMu, &YMu1);
        *J = RtcppBesselSeries(Nu, X, -1);
    }
    else
    {
        /* Recur J down to mu just below the turning point, where Steed's fraction converges */
        Count = Nu - X + 1.5 > 0 ? static_cast<long>(Nu - X + 1.5) : 0;
        Mu = Nu - Count;

        double Parity;
        double Ratio = RtcppBesselRatio(Nu, X, -1, &Parity);
        double Value = Parity, Derivative = Ratio * Parity;
        double Order = Nu;
        long Scale = 0;

        for (long Index = 0; Index < Count; Index++)
        {
            double Lower = Order / X * Value + Derivative;

            Derivative = (Order - 1) / X * Lower - Value;
            Value = Lower;
            Order -= 1;
            if (std::fabs(Value) > 0x1p500)
            {
                Value *= 0x1p-500;
                Derivative *= 0x1p-500;
                Scale += 500;
            }
        }

        double RatioMu = Derivative / Value;
        double Wronskian = 2 / (RtcppPi * X);
        double P, Q;

        RtcppBesselSteed(Mu, X, &P, &Q);

        double Gamma = (P - RatioMu) / Q;
        double JMu = std::sqrt(Wronskian / ((P - RatioMu) * Gamma + Q));

        if (Value < 0)
            JMu = -JMu;
        YMu = Gamma * JMu;
        YMu1 = Mu / X * YMu - (Q * JMu + P * YMu);
        *J = RtcppUseSeries(Nu, X) ? RtcppBesselSeries(Nu, X, -1) : std::_Rt_scalbln(Parity * JMu / Value, -Scale);
    }

    double Previous = YMu, Current = YMu1;

    for (long Index = 1; Index <= Count && std::isfinite(Previous); Index++)
    {
        double Next = 2 * (Mu + Index) / X * Current - Previous;

        Previous = Current;
        Current = Next;
    }
    *Y = Previous;
}

/* I(nu, x) and K(nu, x) for nu >= 0 and x > 0 */
static
void
RtcppBesselIK(
    double Nu,
    double X,
    double *I,
    double *K)
{
    if (X >= 25 && Nu * Nu <= 4 * X)
    {
        double Shift = 4 * Nu * Nu;
        double SumI = 1, SumK = 1, Term = 1;

        for (int Index = 1; Index < 200; Index++)
        {
            double Odd = 2.0 * Index - 1;
            double Next = Term * (Shift - Odd * Odd) / (8 * Index * X);

            if (std::fabs(Next) > std::fabs(Term) && Odd > 2 * Nu)
                break;
            Term = Next;
            SumK += Term;
            SumI += (Index & 1) ? -Term : Term;
            if (std::fabs(Term) < 0.25 * RtcppEpsilon)
                break;
        }

        double Half = std::exp(0.5 * X);

        *I = Half / std::sqrt(2 * RtcppPi * X) * SumI * Half;
        *K = std::sqrt(RtcppPi / (2 * X)) * SumK / Half / Half;
        return;
    }

    long Count = static_cast<long>(Nu + 0.5);
    double Mu = Nu - Count;
    double K0, K1;

    /* Above x = 1 the K values come scaled by e^x */
    bool Scaled = X > 1;

    if (Scaled)
        RtcppBesselKIntegral(Mu, X, &K0, &K1);
    else
        RtcppBesselKTemme(Mu, X, &K0, &K1);

    if (X <= 2)
    {
        *I = RtcppBesselSeries(Nu, X, 1);
    }
    else
    {
        /* With K scaled by e^x the Wronskian gives I(mu) scaled by e^-x */
        double Parity;
        double Ratio = RtcppBesselRatio(Nu, X, 1, &Parity);
        double Value = 1, Derivative = Ratio;
        double Order = Nu;
        long Scale = 0;

        for (long Index = 0; Index < Count; Index++)
        {
            double Lower = Order / X * Value + Derivative;

            Derivative = (Order - 1) / X * Lower + Value;
            Value = Lower;
            Order -= 1;
            if (Value > 0x1p500)
            {
                Value *= 0x1p-500;
                Derivative *= 0x1p-500;
                Scale += 500;
            }
        }

        double RatioMu = Derivative / Value;
        double IMu = (1 / X) / (RatioMu * K0 - (Mu / X * K0 - K1));
        double Half = std::exp(0.5 * X);

        *I = RtcppUseSeries(Nu, X) ? RtcppBesselSeries(Nu, X, 1) : std::_Rt_scalbln(IMu / Value, -Scale) * Half * Half;
    }

    double Previous = K0, Current = K1;

    for (long Index = 1; Index <= Count && std::isfinite(Previous); Index++)
    {
        double Next = 2 * (Mu + Index) / X * Current + Previous;

        Previous = Current;
        Current = Next;
    }
    if (Scaled)
    {
        double Half = std::exp(0.5 * X);

        Previous = Previous / Half / Half;
    }
    *K = Previous;
}

static
bool
RtcppIsOdd(
    double Value)
{
    return std::fmod(Value, 2.0) != 0;
}

double
std::_Rt_cyl_bessel_j(
    double Nu,
    double X) noexcept
{
    double J, Y;

    if (std::isnan(Nu) || std::isnan(X))
        return Nu + X;
    if (X < 0 || std::isinf(Nu))
        return RtcppDomainError();
    if (Nu < 0)
    {
        if (RtcppIsInteger(Nu))
        {
            J = _Rt_cyl_bessel_j(-Nu, X);
            return RtcppIsOdd(Nu) ? -J : J;
        }
        if (X == 0)
            return RtcppRangeError(RtcppInfinity());
        if (std::isinf(X))
            return 0.0;
        RtcppBesselJY(-Nu, X, &J, &Y);
        return RtcppCheckOverflow(RtcppCosPi(Nu) * J + RtcppSinPi(Nu) * Y);
    }
    if (X == 0)
        return Nu == 0 ? 1.0 : 0.0;
    if (std::isinf(X))
        return 0.0;
    if (RtcppUseSeries(Nu, X))
        return RtcppBesselSeries(Nu, X, -1);
    RtcppBesselJY(Nu, X, &J, &Y);
    return J;
}

double
std::_Rt_cyl_neumann(
    double Nu,
    double X) noexcept
{
    double J, Y;

    if (std::isnan(Nu) || std::isnan(X))
        return Nu + X;
    if (X < 0 || std::isinf(Nu))
        return RtcppDomainError();
    if (X == 0)
        return RtcppRangeError(-RtcppInfinity());
    if (std::isinf(X))
        return 0.0;
    if (Nu < 0)
    {
        if (RtcppIsInteger(Nu))
        {
            Y = _Rt_cyl_neumann(-Nu, X);
            return RtcppIsOdd(Nu) ? -Y : Y;
        }
        RtcppBesselJY(-Nu, X, &J, &Y);
        return RtcppCheckOverflow(-RtcppSinPi(Nu) * J + RtcppCosPi(Nu) * Y);
    }
    RtcppBesselJY(Nu, X, &J, &Y);
    return RtcppCheckOverflow(Y);
}

double
std::_Rt_cyl_bessel_i(
    double Nu,
    double X) noexcept
{
    double I, K;

    if (std::isnan(Nu) || std::isnan(X))
        return Nu + X;
    if (X < 0 || std::isinf(Nu))
        return RtcppDomainError();
    if (X == 0)
    {
        if (Nu == 0)
            return 1.0;
        if (Nu > 0 || RtcppIsInteger(Nu))
            return 0.0;
        return RtcppRangeError(RtcppInfinity());
    }
    if (std::isinf(X))
        return RtcppInfinity();
    if (Nu < 0)
    {
        RtcppBesselIK(-Nu, X, &I, &K);
        if (RtcppIsInteger(Nu))
            return RtcppCheckOverflow(I);
        return RtcppCheckOverflow(I - (2 / RtcppPi) * RtcppSinPi(Nu) * K);
    }
    RtcppBesselIK(Nu, X, &I, &K);
    return RtcppCheckOverflow(I);
}

double
std::_Rt_cyl_bessel_k(
    double Nu,
    double X) noexcept
{
    double I, K;

    if (std::isnan(Nu) || std::isnan(X))
        return Nu + X;
    if (X < 0 || std::isinf(Nu))
        return RtcppDomainError();
    if (X == 0)
        return RtcppRangeError(RtcppInfinity());
    if (std::isinf(X))
        return 0.0;
    RtcppBesselIK(std::fabs(Nu), X, &I, &K);
    return RtcppCheckOverflow(K);
}

double
std::_Rt_sph_bessel(
    unsigned Degree,
    double X) noexcept
{
    if (std::isnan(X))
        return X;
    if (X < 0)
        return RtcppDomainError();
    if (X == 0)
        return Degree == 0 ? 1.0 : 0.0;
    if (std::isinf(X))
        return 0.0;
    return std::sqrt(RtcppPi / (2 * X)) * _Rt_cyl_bessel_j(Degree + 0.5, X);
}

double
std::_Rt_sph_neumann(
    unsigned Degree,
    double X) noexcept
{
    if (std::isnan(X))
        return X;
    if (X < 0)
        return RtcppDomainError();
    if (X == 0)
        return RtcppRangeError(-RtcppInfinity());
    if (std::isinf(X))
        return 0.0;
    return RtcppCheckOverflow(std::sqrt(RtcppPi / (2 * X)) * _Rt_cyl_neumann(Degree + 0.5, X));
}
