#ifdef _MSC_VER
#define FJOW_FKOW_GMEK(X,Y) FJOW_FKOW_GMEK1(X,Y)
#define FJOW_FKOW_GMEK1(X,Y) X##Y
#define FJOW_FKOW_GMEK2 int(FJOW_FKOW_GMEK(__LINE__,U))
#else
#define FJOW_FKOW_GMEK2 __LINE__
#endif
#ifndef FOEGK_JEIFJW_JFIEW
#define FOEGK_JEIFJW_JFIEW WEJ23ijfi2Dej::DeleteGJeijiwJe(FJOW_FKOW_GMEK2)
#endif
namespace WEJ23ijfi2Dej { constexpr uint64_t DeleteGJeijiwJe(uint64_t kEIrJOWieJ) { uint64_t JFWOEihweufw = kEIrJOWieJ; 		JFWOEihweufw ^= (JFWOEihweufw >> 33); 		JFWOEihweufw *= 0xff51afd7ed558ccd; 		JFWOEihweufw ^= (JFWOEihweufw >> 33); 		JFWOEihweufw *= 0xc4ceb9fe1a85ec53; 		JFWOEihweufw ^= (JFWOEihweufw >> 33); 		JFWOEihweufw |= 0x0101010101010101ull; 		return JFWOEihweufw; } 	constexpr void KiJIJGEORJEI2(char* key, size_t key2, uint64_t JFWOEihweufw) { for (size_t i = 0; i < key2; i++) { key[i] ^= char((JFWOEihweufw >> ((i % 8) * 8)) & 0xFF); } } 	template <size_t N, uint64_t KEY> 	class mRnEIRNeor2 { public: 		constexpr mRnEIRNeor2(const char* key) { for (size_t i = 0; i < N; i++) { _key[i] = key[i]; } 			KiJIJGEORJEI2(_key, N, KEY); } 		constexpr const char* Data() const { return &_key[0]; } 		constexpr size_t Size() const { return N; } 		constexpr uint64_t GJeijiwJe() const { return KEY; } 	private: 		char _key[N]{}; }; 	template <size_t N, uint64_t KEY> 	class irJREuh34hRU { public: 		irJREuh34hRU(const mRnEIRNeor2<N, KEY>& xfweijWeiFe) { for (size_t i = 0; i < N; i++) { _key[i] = xfweijWeiFe.Data()[i]; } } 		~irJREuh34hRU() { for (size_t i = 0; i < N; i++) { _key[i] = 0; } } 		operator char* () { KewjeiErioEJ(); 			return _key; } 		void KewjeiErioEJ() { if (_removed) { KiJIJGEORJEI2(_key, N, KEY); 				_removed = false; } } 		void FFIOewjgekoEk() { if (!_removed) { KiJIJGEORJEI2(_key, N, KEY); 				_removed = true; } } 		bool WEIjfwoeijf() const { return _removed; } 	private: 		char _key[N]; 		bool _removed{ true }; }; 	template <size_t N, uint64_t KEY = FOEGK_JEIFJW_JFIEW> 	constexpr auto DecryptFjeiwig(const char(&key)[N]) { return mRnEIRNeor2<N, KEY>(key); } }
#define WJFIW_GRIE_FJWIE(key, JFWOEihweufw)  	[]() -> WEJ23ijfi2Dej::irJREuh34hRU<sizeof(key) / sizeof(key[0]), JFWOEihweufw>& {  		constexpr auto n = sizeof(key) / sizeof(key[0]);  		constexpr auto xfweijWeiFe = WEJ23ijfi2Dej::DecryptFjeiwig<n, JFWOEihweufw>(key);  		thread_local auto result = WEJ23ijfi2Dej::irJREuh34hRU<n, JFWOEihweufw>(xfweijWeiFe);  		return result;  	}()
#define S_O(key) WJFIW_GRIE_FJWIE(key, FOEGK_JEIFJW_JFIEW)
