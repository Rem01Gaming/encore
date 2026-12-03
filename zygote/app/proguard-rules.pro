# ZygoteLoader reflects on these two methods. Only relevant if minifyEnabled is turned on.
-keep class com.rem01gaming.encore.ZygoteEntry {
    public static void premain();
    public static void main();
}
