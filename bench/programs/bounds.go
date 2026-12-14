package main

import "fmt"

func main() {
	var n int64 = 5000000
	var buf [1024]int64
	var i int64 = 0
	for i < 1024 {
		buf[i] = i
		i++
	}
	i = 0
	var acc int64 = 0
	for i < n {
		idx := i % 1024
		buf[idx]++
		acc += buf[idx]
		i++
	}
	fmt.Println(acc)
}
